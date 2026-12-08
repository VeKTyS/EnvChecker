// Tests for the OK/KO rules and the report text. They use fake values, not the real PC.
// The program returns the number of failed tests, so 0 means all tests passed.

#include "../src/EnvAudit.hpp"

#include <iostream>
#include <string>

using namespace envchecker::audit;

namespace {

int failures = 0;

void expectEqual(const std::string& actual, const std::string& expected, const std::string& label) {
    if (actual == expected) return;
    ++failures;
    std::cout << "FAIL " << label << "\n  attendu : [" << expected << "]\n  obtenu  : [" << actual << "]\n";
}

void expectTrue(bool condition, const std::string& label) {
    if (condition) return;
    ++failures;
    std::cout << "FAIL " << label << "\n";
}

std::string line(const CheckResult& result) { return formatLine(result); }

} // namespace

int main() {
    // Defender
    expectEqual(line(evaluateDefender(true)), "Defender (temps réel)  : OK", "defender actif");
    expectEqual(line(evaluateDefender(false)), "Defender (temps réel)  : KO (désactivé)", "defender inactif");

    // Firewall is OK only if the 3 profiles are on. KO lists the profiles that are off.
    expectEqual(line(evaluateFirewall(true, true, true)), "Pare-feu (3 profils)   : OK", "pare-feu 3/3");
    expectEqual(line(evaluateFirewall(true, true, false)), "Pare-feu (3 profils)   : KO (désactivé : Public)",
                "pare-feu public off");
    expectEqual(line(evaluateFirewall(false, true, false)),
                "Pare-feu (3 profils)   : KO (désactivé : Domaine, Public)", "pare-feu domaine et public off");
    expectEqual(line(evaluateFirewall(false, false, false)),
                "Pare-feu (3 profils)   : KO (désactivé : Domaine, Privé, Public)", "pare-feu tout off");

    // Windows gives 0 for off, 1 for on, 2 for unknown. Any other number must also give Unknown.
    expectTrue(toBitLockerProtection(0) == BitLockerProtection::Off, "wmi 0 -> Off");
    expectTrue(toBitLockerProtection(1) == BitLockerProtection::On, "wmi 1 -> On");
    expectTrue(toBitLockerProtection(2) == BitLockerProtection::Unknown, "wmi 2 -> Unknown");
    expectTrue(toBitLockerProtection(7) == BitLockerProtection::Unknown, "wmi 7 -> Unknown");

    // Windows gives 0 for decrypted, 1 for encrypted, 2 to 5 for running or paused. Others give Unknown.
    expectTrue(toBitLockerEncryption(0) == BitLockerEncryption::Decrypted, "conversion 0 -> Decrypted");
    expectTrue(toBitLockerEncryption(1) == BitLockerEncryption::Encrypted, "conversion 1 -> Encrypted");
    expectTrue(toBitLockerEncryption(2) == BitLockerEncryption::InProgress, "conversion 2 -> InProgress");
    expectTrue(toBitLockerEncryption(5) == BitLockerEncryption::InProgress, "conversion 5 -> InProgress");
    expectTrue(toBitLockerEncryption(6) == BitLockerEncryption::Unknown, "conversion 6 -> Unknown");

    using P = BitLockerProtection;
    using E = BitLockerEncryption;
    expectEqual(line(evaluateBitLocker("C:", P::On, E::Encrypted)), "BitLocker (C:)         : OK",
                "bitlocker protege");
    // Protection off: the reason tells what to do.
    expectEqual(line(evaluateBitLocker("C:", P::Off, E::Decrypted)),
                "BitLocker (C:)         : KO (disque non chiffré)", "bitlocker jamais active");
    expectEqual(line(evaluateBitLocker("C:", P::Off, E::Encrypted)),
                "BitLocker (C:)         : KO (protection suspendue)", "bitlocker suspendu");
    expectEqual(line(evaluateBitLocker("C:", P::Off, E::InProgress)),
                "BitLocker (C:)         : KO (chiffrement en cours)", "bitlocker en cours");
    expectEqual(line(evaluateBitLocker("C:", P::Off, E::Unknown)),
                "BitLocker (C:)         : KO (protection désactivée)", "bitlocker raison inconnue");
    expectEqual(line(evaluateBitLocker("C:", P::Unknown, E::Encrypted)),
                "BitLocker (C:)         : ERREUR (état inconnu (volume verrouillé ?))", "bitlocker inconnu");

    // If the UAC value is missing, Windows keeps UAC on.
    expectEqual(line(evaluateUac(1)), "UAC                    : OK", "uac 1");
    expectEqual(line(evaluateUac(0)), "UAC                    : KO (désactivé)", "uac 0");
    expectEqual(line(evaluateUac(std::nullopt)), "UAC                    : OK", "uac absent");

    // The line we get when the program is not run as admin.
    expectEqual(line({"BitLocker (C:)", Status::Error, "admin requis"}),
                "BitLocker (C:)         : ERREUR (admin requis)", "erreur admin");

    // The full report has a date line, then one line per check.
    expectEqual(formatReport({evaluateUac(1), evaluateDefender(false)}, "08/12/2026 15:42"),
                "Audit du 08/12/2026 15:42\n"
                "UAC                    : OK\n"
                "Defender (temps réel)  : KO (désactivé)\n",
                "rapport complet");

    std::cout << (failures == 0 ? "Tous les tests passent.\n" : "Des tests echouent.\n");
    return failures;
}
