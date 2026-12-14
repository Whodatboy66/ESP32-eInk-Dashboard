#pragma once
// Public key for OTA manifest signatures (ECDSA P-256), made by tools/ota/make_signing_key.sh.
// The matching private key is the GitHub secret OTA_SIGNING_KEY (never in this repository).
// Changing this key locks out devices with the old key until they are flashed over USB.
static const char OTA_PUBLIC_KEY_PEM[] =
    "-----BEGIN PUBLIC KEY-----\n"
    "MFkwEwYHKoZIzj0CAQYIKoZIzj0DAQcDQgAE0z5+otIYM9sxWxIlGw9b7PsH2FUj\n"
    "oc0FHEBKSRLZnExXGKb414CFS/jSUTw66IiFDKQleNf22m2qWKni2/UcMg==\n"
    "-----END PUBLIC KEY-----\n"
    ;
