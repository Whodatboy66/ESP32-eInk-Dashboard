#pragma once
// Public key for OTA manifest signatures (ECDSA P-256), made by tools/ota/make_signing_key.sh.
// The matching private key is the GitHub secret OTA_SIGNING_KEY (never in this repository).
// Changing this key locks out devices with the old key until they are flashed over USB.
static const char OTA_PUBLIC_KEY_PEM[] =
    "-----BEGIN PUBLIC KEY-----\n"
    "MFkwEwYHKoZIzj0CAQYIKoZIzj0DAQcDQgAEUzgwaHCH8H68kzCDiazNsS2h/g6D\n"
    "IT9ofapg1Km1fvF1aSW8B9iGyuPr7rkMU0xMiVvcdjyWKHUPoTE6odVlhQ==\n"
    "-----END PUBLIC KEY-----\n"
    ;
