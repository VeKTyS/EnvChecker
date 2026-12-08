#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace envchecker::audit {

enum class Status { Ok, Ko, Error };

struct CheckResult {
    std::string name;
    Status status;
    std::string detail; // Short reason shown after KO or ERREUR. Empty for OK.
};

// BitLocker protection of a drive.
enum class BitLockerProtection { Off, On, Unknown };

// Encryption state of a drive. It tells why protection is off: never encrypted, or suspended.
enum class BitLockerEncryption { Decrypted, Encrypted, InProgress, Unknown };

// Turn the numbers given by Windows into the enums above. Unexpected numbers give Unknown.
[[nodiscard]] BitLockerProtection toBitLockerProtection(std::uint32_t wmiProtectionStatus);
[[nodiscard]] BitLockerEncryption toBitLockerEncryption(std::uint32_t wmiConversionStatus);

// These functions only decide OK or KO from values. They do not read the PC, so tests can call them.
[[nodiscard]] CheckResult evaluateDefender(bool realTimeProtectionEnabled);
[[nodiscard]] CheckResult evaluateFirewall(bool domainEnabled, bool privateEnabled, bool publicEnabled);
// On gives OK, Unknown gives ERREUR. Off gives KO, and the encryption state gives the reason.
[[nodiscard]] CheckResult evaluateBitLocker(const std::string& drive, BitLockerProtection protection,
                                            BitLockerEncryption encryption);
// No value means EnableLUA is not in the registry. Windows then keeps UAC on, so the result is OK.
[[nodiscard]] CheckResult evaluateUac(std::optional<std::uint32_t> enableLua);

// These functions build the text of the report.
[[nodiscard]] std::string formatLine(const CheckResult& result);
[[nodiscard]] std::string formatReport(const std::vector<CheckResult>& results, const std::string& timestamp);

// Reads the PC and runs all checks. A failed check gives Status::Error, so this never throws.
[[nodiscard]] std::vector<CheckResult> runAudit() noexcept;

// Runs the audit, shows it and writes reports\audit_YYYY-MM-DD_HH-MM-SS.txt in the current folder.
// Returns 0 if it worked, 1 if the file could not be written.
[[nodiscard]] int runAuditCommand();

} // namespace envchecker::audit
