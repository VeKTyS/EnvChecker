#include "EnvAudit.hpp"

#include <algorithm>
#include <cstdio>
#include <ctime>
#include <exception>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>

#include <windows.h>
#include <netfw.h>
#include <wbemidl.h>

namespace envchecker::audit {

namespace {

const std::string kDefenderName = "Defender (temps réel)";
const std::string kFirewallName = "Pare-feu (3 profils)";
const std::string kUacName = "UAC";

std::string bitLockerName(const std::string& drive) { return "BitLocker (" + drive + ")"; }

CheckResult okOrKo(const std::string& name, bool compliant, const std::string& reasonIfKo) {
    if (compliant) return {name, Status::Ok, ""};
    return {name, Status::Ko, reasonIfKo};
}

// Counts the letters shown on screen. In UTF-8 "é" takes 2 bytes but is 1 letter,
// so we skip the extra bytes (they all start with the bits 10).
std::size_t displayWidth(const std::string& text) {
    return static_cast<std::size_t>(std::count_if(text.begin(), text.end(), [](char c) {
        return (static_cast<unsigned char>(c) & 0xC0) != 0x80;
    }));
}

} // namespace

CheckResult evaluateDefender(bool realTimeProtectionEnabled) {
    return okOrKo(kDefenderName, realTimeProtectionEnabled, "désactivé");
}

CheckResult evaluateFirewall(bool domainEnabled, bool privateEnabled, bool publicEnabled) {
    // Lists the profiles that are off, for example "désactivé : Domaine, Public".
    std::string offProfiles;
    auto addIfOff = [&offProfiles](bool enabled, const char* profile) {
        if (enabled) return;
        if (!offProfiles.empty()) offProfiles += ", ";
        offProfiles += profile;
    };
    addIfOff(domainEnabled, "Domaine");
    addIfOff(privateEnabled, "Privé");
    addIfOff(publicEnabled, "Public");
    return okOrKo(kFirewallName, offProfiles.empty(), "désactivé : " + offProfiles);
}

BitLockerProtection toBitLockerProtection(std::uint32_t wmiProtectionStatus) {
    switch (wmiProtectionStatus) {
    case 0: return BitLockerProtection::Off;
    case 1: return BitLockerProtection::On;
    default: return BitLockerProtection::Unknown;
    }
}

BitLockerEncryption toBitLockerEncryption(std::uint32_t wmiConversionStatus) {
    // Windows uses 0 = decrypted, 1 = encrypted, 2 to 5 = encryption or decryption running or paused.
    switch (wmiConversionStatus) {
    case 0: return BitLockerEncryption::Decrypted;
    case 1: return BitLockerEncryption::Encrypted;
    case 2: case 3: case 4: case 5: return BitLockerEncryption::InProgress;
    default: return BitLockerEncryption::Unknown;
    }
}

namespace {

// Why BitLocker protection is off. No default case, so the compiler warns if the enum gets a new value.
std::string bitLockerOffReason(BitLockerEncryption encryption) {
    switch (encryption) {
    case BitLockerEncryption::Decrypted: return "disque non chiffré";
    case BitLockerEncryption::Encrypted: return "protection suspendue";
    case BitLockerEncryption::InProgress: return "chiffrement en cours";
    case BitLockerEncryption::Unknown: break;
    }
    return "protection désactivée";
}

} // namespace

CheckResult evaluateBitLocker(const std::string& drive, BitLockerProtection protection,
                              BitLockerEncryption encryption) {
    switch (protection) {
    case BitLockerProtection::Off: return {bitLockerName(drive), Status::Ko, bitLockerOffReason(encryption)};
    case BitLockerProtection::On: return {bitLockerName(drive), Status::Ok, ""};
    case BitLockerProtection::Unknown: break;
    }
    return {bitLockerName(drive), Status::Error, "état inconnu (volume verrouillé ?)"};
}

CheckResult evaluateUac(std::optional<std::uint32_t> enableLua) {
    // If the value is missing, Windows keeps UAC on by default.
    return okOrKo(kUacName, enableLua.value_or(1) == 1, "désactivé");
}

std::string formatLine(const CheckResult& result) {
    constexpr std::size_t kNameColumnWidth = 22;
    std::string line = result.name;
    const std::size_t width = displayWidth(result.name);
    if (width < kNameColumnWidth) line.append(kNameColumnWidth - width, ' ');
    line += " : ";
    switch (result.status) {
    case Status::Ok: line += "OK"; break;
    case Status::Ko: line += result.detail.empty() ? "KO" : "KO (" + result.detail + ")"; break;
    case Status::Error: line += "ERREUR (" + result.detail + ")"; break;
    }
    return line;
}

std::string formatReport(const std::vector<CheckResult>& results, const std::string& timestamp) {
    std::string report = "Audit du " + timestamp + "\n";
    for (const CheckResult& result : results) report += formatLine(result) + "\n";
    return report;
}

// Everything below reads the PC with Windows APIs.

namespace {

// Holds a COM object and releases it when it goes out of scope.
template <typename T>
class ComPtr {
public:
    ComPtr() = default;
    ComPtr(const ComPtr&) = delete;
    ComPtr& operator=(const ComPtr&) = delete;
    ~ComPtr() { reset(); }

    T** put() { reset(); return &ptr_; }
    T* get() const { return ptr_; }
    T* operator->() const { return ptr_; }

private:
    void reset() {
        if (ptr_ != nullptr) ptr_->Release();
        ptr_ = nullptr;
    }
    T* ptr_ = nullptr;
};

// Holds a Windows text string (BSTR) and frees it at the end.
class Bstr {
public:
    explicit Bstr(const std::wstring& text) : value_(SysAllocString(text.c_str())) {}
    Bstr(const Bstr&) = delete;
    Bstr& operator=(const Bstr&) = delete;
    ~Bstr() { SysFreeString(value_); }
    operator BSTR() const { return value_; }

private:
    BSTR value_;
};

// Holds a value returned by WMI and frees it at the end.
class Variant {
public:
    Variant() { VariantInit(&value_); }
    Variant(const Variant&) = delete;
    Variant& operator=(const Variant&) = delete;
    ~Variant() { VariantClear(&value_); }
    VARIANT* put() { VariantClear(&value_); return &value_; }
    const VARIANT& get() const { return value_; }

private:
    VARIANT value_;
};

// Starts COM for the audit and stops it at the end.
// If the program already started COM in another mode, we can still use it, but we must not stop it.
class ComScope {
public:
    ComScope() : hr_(CoInitializeEx(nullptr, COINIT_MULTITHREADED)) {}
    ComScope(const ComScope&) = delete;
    ComScope& operator=(const ComScope&) = delete;
    ~ComScope() { if (SUCCEEDED(hr_)) CoUninitialize(); }

private:
    HRESULT hr_;
};

// Thrown when a Windows call fails. runAudit() turns it into an ERREUR line.
class CheckFailure : public std::exception {
public:
    explicit CheckFailure(std::string reason) : reason_(std::move(reason)) {}
    const char* what() const noexcept override { return reason_.c_str(); }

private:
    std::string reason_;
};

// Turns a Windows error code into a short message.
std::string describeHresult(HRESULT hr) {
    if (hr == static_cast<HRESULT>(WBEM_E_ACCESS_DENIED) || hr == E_ACCESSDENIED) return "admin requis";
    if (hr == static_cast<HRESULT>(WBEM_E_INVALID_NAMESPACE) || hr == static_cast<HRESULT>(WBEM_E_INVALID_CLASS))
        return "fonction absente sur ce poste";
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "code 0x%08lX", static_cast<unsigned long>(hr));
    return buffer;
}

void throwIfFailed(HRESULT hr) {
    if (FAILED(hr)) throw CheckFailure(describeHresult(hr));
}

// Runs a WMI query and gives back the first result.
void queryFirstWmiRow(const std::wstring& wmiNamespace, const std::wstring& wql, ComPtr<IWbemClassObject>& row) {
    ComPtr<IWbemLocator> locator;
    throwIfFailed(CoCreateInstance(CLSID_WbemLocator, nullptr, CLSCTX_INPROC_SERVER, IID_IWbemLocator,
                                   reinterpret_cast<void**>(locator.put())));

    ComPtr<IWbemServices> services;
    throwIfFailed(locator->ConnectServer(Bstr(wmiNamespace), nullptr, nullptr, nullptr, 0, nullptr, nullptr,
                                         services.put()));

    // Security is set only for this connection, so the rest of the program is not affected.
    throwIfFailed(CoSetProxyBlanket(services.get(), RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, nullptr,
                                    RPC_C_AUTHN_LEVEL_CALL, RPC_C_IMP_LEVEL_IMPERSONATE, nullptr, EOAC_NONE));

    ComPtr<IEnumWbemClassObject> rows;
    throwIfFailed(services->ExecQuery(Bstr(L"WQL"), Bstr(wql),
                                      WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY, nullptr, rows.put()));

    ULONG rowCount = 0;
    throwIfFailed(rows->Next(static_cast<long>(WBEM_INFINITE), 1, row.put(), &rowCount));
    if (rowCount == 0) throw CheckFailure("aucune donnée renvoyée");
}

bool readWmiBool(const ComPtr<IWbemClassObject>& row, const wchar_t* property) {
    Variant value;
    throwIfFailed(row->Get(property, 0, value.put(), nullptr, nullptr));
    if (value.get().vt != VT_BOOL) throw CheckFailure("valeur illisible");
    return value.get().boolVal == VARIANT_TRUE;
}

std::uint32_t readWmiNumber(const ComPtr<IWbemClassObject>& row, const wchar_t* property) {
    Variant value;
    throwIfFailed(row->Get(property, 0, value.put(), nullptr, nullptr));
    // WMI gives these numbers as VT_I4.
    if (value.get().vt != VT_I4) throw CheckFailure("valeur illisible");
    return static_cast<std::uint32_t>(value.get().lVal);
}

CheckResult checkDefender() {
    ComPtr<IWbemClassObject> row;
    queryFirstWmiRow(L"ROOT\\Microsoft\\Windows\\Defender",
                     L"SELECT RealTimeProtectionEnabled FROM MSFT_MpComputerStatus", row);
    return evaluateDefender(readWmiBool(row, L"RealTimeProtectionEnabled"));
}

CheckResult checkFirewall() {
    ComPtr<INetFwPolicy2> policy;
    // __uuidof takes the IDs from netfw.h, so no extra library is needed.
    throwIfFailed(CoCreateInstance(__uuidof(NetFwPolicy2), nullptr, CLSCTX_INPROC_SERVER, __uuidof(INetFwPolicy2),
                                   reinterpret_cast<void**>(policy.put())));

    auto isEnabled = [&policy](NET_FW_PROFILE_TYPE2 profile) {
        VARIANT_BOOL enabled = VARIANT_FALSE;
        throwIfFailed(policy->get_FirewallEnabled(profile, &enabled));
        return enabled == VARIANT_TRUE;
    };
    return evaluateFirewall(isEnabled(NET_FW_PROFILE2_DOMAIN), isEnabled(NET_FW_PROFILE2_PRIVATE),
                            isEnabled(NET_FW_PROFILE2_PUBLIC));
}

std::string systemDrive() {
    char buffer[8] = {};
    const DWORD length = GetEnvironmentVariableA("SystemDrive", buffer, sizeof(buffer));
    return (length == 0 || length >= sizeof(buffer)) ? "C:" : std::string(buffer, length);
}

CheckResult checkBitLocker() {
    const std::string drive = systemDrive();
    try {
        const std::wstring wideDrive(drive.begin(), drive.end()); // Safe: a drive name like "C:" is plain ASCII.
        ComPtr<IWbemClassObject> row;
        queryFirstWmiRow(L"ROOT\\CIMV2\\Security\\MicrosoftVolumeEncryption",
                         L"SELECT ProtectionStatus, ConversionStatus FROM Win32_EncryptableVolume WHERE DriveLetter='" +
                             wideDrive + L"'",
                         row);
        return evaluateBitLocker(drive, toBitLockerProtection(readWmiNumber(row, L"ProtectionStatus")),
                                 toBitLockerEncryption(readWmiNumber(row, L"ConversionStatus")));
    } catch (const CheckFailure& failure) {
        // Caught here so the line still shows the drive, like "BitLocker (C:)".
        return {bitLockerName(drive), Status::Error, failure.what()};
    }
}

CheckResult checkUac() {
    DWORD value = 0;
    DWORD size = sizeof(value);
    const LSTATUS rc = RegGetValueW(HKEY_LOCAL_MACHINE,
                                    L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Policies\\System",
                                    L"EnableLUA", RRF_RT_REG_DWORD, nullptr, &value, &size);
    if (rc == ERROR_FILE_NOT_FOUND) return evaluateUac(std::nullopt);
    if (rc != ERROR_SUCCESS) throw CheckFailure("erreur registre " + std::to_string(rc));
    return evaluateUac(value);
}

std::tm localNow() {
    const std::time_t now = std::time(nullptr);
    std::tm local{};
    localtime_s(&local, &now);
    return local;
}

std::string formatTime(const std::tm& time, const char* format) {
    char buffer[64];
    std::strftime(buffer, sizeof(buffer), format, &time);
    return buffer;
}

// Reports go in a "reports" folder, inside the folder the program is started from (run it from poc\audit).
// The full path is used so the message at the end shows where the file is.
std::filesystem::path reportsDirectory() {
    const std::filesystem::path relative = "reports";
    std::error_code error;
    const std::filesystem::path full = std::filesystem::absolute(relative, error);
    return error ? relative : full;
}

} // namespace

std::vector<CheckResult> runAudit() noexcept {
    ComScope com;

    struct Check {
        std::string name;
        std::function<CheckResult()> run;
    };
    const std::vector<Check> checks = {
        {kDefenderName, checkDefender},
        {kFirewallName, checkFirewall},
        {"BitLocker", checkBitLocker},
        {kUacName, checkUac},
    };

    std::vector<CheckResult> results;
    for (const Check& check : checks) {
        try {
            results.push_back(check.run());
        } catch (const std::exception& error) {
            results.push_back({check.name, Status::Error, error.what()});
        } catch (...) {
            results.push_back({check.name, Status::Error, "erreur inconnue"});
        }
    }
    return results;
}

int runAuditCommand() {
    SetConsoleOutputCP(CP_UTF8); // So accents like "é" show correctly in the console.

    // One time for both the report header and the file name, so they always match.
    const std::tm now = localNow();
    const std::vector<CheckResult> results = runAudit();
    const std::string report = formatReport(results, formatTime(now, "%d/%m/%Y %H:%M"));
    std::cout << report;

    const bool needsAdmin = std::any_of(results.begin(), results.end(), [](const CheckResult& r) {
        return r.status == Status::Error && r.detail == "admin requis";
    });
    if (needsAdmin) std::cout << "\nRelancez en administrateur pour vérifier BitLocker.\n";

    // A new file each time, so old reports are kept.
    std::error_code ignored; // If the folder can't be made, the write below fails and says so.
    std::filesystem::create_directories(reportsDirectory(), ignored);
    const std::filesystem::path reportPath =
        reportsDirectory() / ("audit_" + formatTime(now, "%Y-%m-%d_%H-%M-%S") + ".txt");
    std::ofstream file(reportPath, std::ios::binary);
    file << report;
    if (!file) {
        std::cerr << "Impossible d'écrire " << reportPath.string() << "\n";
        return 1;
    }
    std::cout << "\nRapport écrit dans " << reportPath.string() << "\n";
    return 0;
}

} // namespace envchecker::audit

// Entry point when EnvAudit.cpp is built on its own.
// The tests, or any other program using the audit, build with -DENV_AUDIT_NO_MAIN to remove it.
#ifndef ENV_AUDIT_NO_MAIN
int main() {
    return envchecker::audit::runAuditCommand();
}
#endif
