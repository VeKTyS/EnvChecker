# Environment audit

Depuis `poc\audit` :

```
g++ -std=c++20 src/EnvAudit.cpp -o env_audit.exe -static -lole32 -loleaut32 -lwbemuuid
.\env_audit.exe
```

Tests :

```
g++ -std=c++20 -DENV_AUDIT_NO_MAIN tests/EnvAuditTests.cpp src/EnvAudit.cpp -o env_audit_tests.exe -static -lole32 -loleaut32 -lwbemuuid
.\env_audit_tests.exe
```

En admin (BitLocker) : lancer `.\env_audit.exe` dans un PowerShell ouvert en administrateur.
