<<<<<<< HEAD
// mbedtls_config.h â€” configuration MINIMALE de mbedTLS 2.28.8 pour le canal TLS
// du rover (option CMake ROVER_TLS=ON, port 4243, altcp_tls).
// Selectionnee via PICO_MBEDTLS_CONFIG_FILE dans CMakeLists.txt (MBEDTLS_CONFIG_FILE).
//
// Objectif TAILLE : un seul serveur TLS 1.2, suite TLS-ECDHE-ECDSA-WITH-AES-128-GCM-SHA256,
// certificat ECDSA P-256 auto-signe embarque en DER (src/tls_cert.h, ~0,5 Ko).
// Pas de RSA, pas de TLS 1.3, pas de PEM/base64 (DER embarque), pas de cache de
// session, pas de renegociation, pas de debug, pas de platform memory (mbedTLS
// utilise calloc/free de newlib directement -> tas RP2040, pas le heap lwIP).
//
// Entropie : MBEDTLS_NO_PLATFORM_ENTROPY (pas de /dev/urandom sur Pico) +
// MBEDTLS_ENTROPY_HARDWARE_ALT -> mbedtls_hardware_poll() fourni par pico_mbedtls.c
// (get_rand_64(), pico_rand) : source forte unique, suffisante pour ctr_drbg.
//
// Buffers SSL reduits : 2048 o in/out (cert ~0,5 Ko, ClientHello < 1 Ko) au lieu
// des 16 Ko x2 par defaut -> ~28 Ko de RAM economises par connexion.
#ifndef MBEDTLS_CONFIG_H
#define MBEDTLS_CONFIG_H

// La config est incluse EN PREMIER dans chaque TU mbedTLS (via build_info.h) :
// on en profite pour fournir <limits.h> (INT_MAX/UINT_MAX utilises par oid.c).
#include <limits.h>

// ---- noyau SSL ----
#define MBEDTLS_SSL_TLS_C
#define MBEDTLS_SSL_SRV_C
// MBEDTLS_SSL_CLI_C est OBLIGATOIRE : altcp_tls_mbedtls.c appelle
// mbedtls_ssl_get_session/set_session (declares sous MBEDTLS_SSL_CLI_C dans ssl.h)
#define MBEDTLS_SSL_CLI_C
#define MBEDTLS_SSL_PROTO_TLS1_2
//#define MBEDTLS_SSL_PROTO_TLS1_3      // off : plus gros (hkdf, ssl_tls13)
// mbedtls_ssl_session.start (utilise par altcp_tls_get_session) -> MBEDTLS_HAVE_TIME
#define MBEDTLS_HAVE_TIME
//#define MBEDTLS_SSL_RENEGOTIATION      // off (defaut)
//#define MBEDTLS_SSL_SESSION_TICKETS    // off (defaut, et ALTCP_MBEDTLS_USE_SESSION_TICKETS=0)
//#define MBEDTLS_SSL_CACHE_C            // off
//#define MBEDTLS_SSL_MAX_FRAGMENT_LENGTH // off : on ne negocie pas la taille max de fragment

// ---- echange de cles : ECDHE-ECDSA (cert P-256) ----
#define MBEDTLS_KEY_EXCHANGE_ECDHE_ECDSA_ENABLED
//#define MBEDTLS_KEY_EXCHANGE_ECDHE_RSA_ENABLED  // off : pas de RSA
//#define MBEDTLS_KEY_EXCHANGE_DHE_RSA_ENABLED    // off
//#define MBEDTLS_KEY_EXCHANGE_ECDHE_PSK_ENABLED  // off

// ---- crypto asymetrique : ECP P-256 + ECDSA (signature) + ECDH (echange) ----
#define MBEDTLS_BIGNUM_C
#define MBEDTLS_ECP_C
#define MBEDTLS_ECP_DP_SECP256R1_ENABLED
//#define MBEDTLS_ECP_DP_SECP384R1_ENABLED        // off
#define MBEDTLS_ECDH_C
#define MBEDTLS_ECDSA_C
//#define MBEDTLS_ECJPAKE_C                       // off
//#define MBEDTLS_RSA_C                           // off
#define MBEDTLS_ASN1_PARSE_C
#define MBEDTLS_ASN1_WRITE_C      // signe ECDSA -> encode la signature en DER

// ---- X.509 / PK (parse du cert + cle DER embarques) ----
#define MBEDTLS_X509_USE_C
#define MBEDTLS_X509_CRT_PARSE_C
//#define MBEDTLS_X509_CRT_WRITE_C    // off
#define MBEDTLS_PK_C
#define MBEDTLS_PK_PARSE_C
//#define MBEDTLS_PK_WRITE_C          // off
//#define MBEDTLS_PEM_PARSE_C         // off : DER embarque, pas de PEM
//#define MBEDTLS_BASE64_C            // off
#define MBEDTLS_OID_C

// ---- chiffrement de record : AES-128-GCM ----
#define MBEDTLS_CIPHER_C
#define MBEDTLS_AES_C
#define MBEDTLS_GCM_C
//#define MBEDTLS_CCM_C               // off
//#define MBEDTLS_CCM_ALT             // off
//#define MBEDTLS_CAMELLIA_C          // off
//#define MBEDTLS_DES_C               // off
//#define MBEDTLS_ARC4_C              // off
//#define MBEDTLS_CHACHA20_C / MBEDTLS_POLY1305_C / MBEDTLS_CHACHAPOLY_C  // off

// ---- hash / PRF ----
#define MBEDTLS_MD_C
#define MBEDTLS_SHA256_C
//#define MBEDTLS_SHA512_C            // off (sinon suite ...-SHA384 dispo, plus gros)
//#define MBEDTLS_SHA1_C              // off
//#define MBEDTLS_MD5_C / RIPEMD160_C // off
// SHA256 hardware RP2040 (pico_sha256 via pico_mbedtls) :
//#define MBEDTLS_SHA256_ALT          // laisse OFF par securite (accel HW non teste ici)

// ---- alea : ctr_drbg + source hardware (pico_rand) ----
#define MBEDTLS_ENTROPY_C
#define MBEDTLS_NO_PLATFORM_ENTROPY
#define MBEDTLS_ENTROPY_HARDWARE_ALT
#define MBEDTLS_CTR_DRBG_C
//#define MBEDTLS_HMAC_DRBG_C         // off
//#define MBEDTLS_TIMING_C            // off (pas de DTLS)
//#define MBEDTLS_HAVEGE_C            // off

// ---- tailles de buffers SSL (RAM) ----
#define MBEDTLS_SSL_IN_CONTENT_LEN   2048
#define MBEDTLS_SSL_OUT_CONTENT_LEN  2048
//#define MBEDTLS_SSL_VARIABLE_BUFFER_LENGTH  // off

// ---- divers ----
#define MBEDTLS_PLATFORM_C            // platform.h -> <limits.h> (INT_MAX dans oid.c) ; calloc/free newlib par defaut
//#define MBEDTLS_PLATFORM_MEMORY     // off : mbedTLS sur le tas newlib, PAS sur le heap lwIP (MEM_SIZE)
//#define MBEDTLS_DEBUG_C             // off
//#define MBEDTLS_ERROR_C             // off
//#define MBEDTLS_VERSION_C           // off
//#define MBEDTLS_NET_C               // off : bio sur altcp, pas de sockets
//#define MBEDTLS_PSA_CRYPTO_C        // off (mbedTLS 2.28 legacy)

#endif // MBEDTLS_CONFIG_H
=======
// mbedtls_config.h â€” configuration MINIMALE de mbedTLS 2.28.8 pour le canal TLS
// du rover (option CMake ROVER_TLS=ON, port 4243, altcp_tls).
// Selectionnee via PICO_MBEDTLS_CONFIG_FILE dans CMakeLists.txt (MBEDTLS_CONFIG_FILE).
//
// Objectif TAILLE : un seul serveur TLS 1.2, suite TLS-ECDHE-ECDSA-WITH-AES-128-GCM-SHA256,
// certificat ECDSA P-256 auto-signe embarque en DER (src/tls_cert.h, ~0,5 Ko).
// Pas de RSA, pas de TLS 1.3, pas de PEM/base64 (DER embarque), pas de cache de
// session, pas de renegociation, pas de debug, pas de platform memory (mbedTLS
// utilise calloc/free de newlib directement -> tas RP2040, pas le heap lwIP).
//
// Entropie : MBEDTLS_NO_PLATFORM_ENTROPY (pas de /dev/urandom sur Pico) +
// MBEDTLS_ENTROPY_HARDWARE_ALT -> mbedtls_hardware_poll() fourni par pico_mbedtls.c
// (get_rand_64(), pico_rand) : source forte unique, suffisante pour ctr_drbg.
//
// Buffers SSL reduits : 2048 o in/out (cert ~0,5 Ko, ClientHello < 1 Ko) au lieu
// des 16 Ko x2 par defaut -> ~28 Ko de RAM economises par connexion.
#ifndef MBEDTLS_CONFIG_H
#define MBEDTLS_CONFIG_H

// La config est incluse EN PREMIER dans chaque TU mbedTLS (via build_info.h) :
// on en profite pour fournir <limits.h> (INT_MAX/UINT_MAX utilises par oid.c).
#include <limits.h>

// ---- noyau SSL ----
#define MBEDTLS_SSL_TLS_C
#define MBEDTLS_SSL_SRV_C
// MBEDTLS_SSL_CLI_C est OBLIGATOIRE : altcp_tls_mbedtls.c appelle
// mbedtls_ssl_get_session/set_session (declares sous MBEDTLS_SSL_CLI_C dans ssl.h)
#define MBEDTLS_SSL_CLI_C
#define MBEDTLS_SSL_PROTO_TLS1_2
//#define MBEDTLS_SSL_PROTO_TLS1_3      // off : plus gros (hkdf, ssl_tls13)
// mbedtls_ssl_session.start (utilise par altcp_tls_get_session) -> MBEDTLS_HAVE_TIME
#define MBEDTLS_HAVE_TIME
//#define MBEDTLS_SSL_RENEGOTIATION      // off (defaut)
//#define MBEDTLS_SSL_SESSION_TICKETS    // off (defaut, et ALTCP_MBEDTLS_USE_SESSION_TICKETS=0)
//#define MBEDTLS_SSL_CACHE_C            // off
//#define MBEDTLS_SSL_MAX_FRAGMENT_LENGTH // off : on ne negocie pas la taille max de fragment

// ---- echange de cles : ECDHE-ECDSA (cert P-256) ----
#define MBEDTLS_KEY_EXCHANGE_ECDHE_ECDSA_ENABLED
//#define MBEDTLS_KEY_EXCHANGE_ECDHE_RSA_ENABLED  // off : pas de RSA
//#define MBEDTLS_KEY_EXCHANGE_DHE_RSA_ENABLED    // off
//#define MBEDTLS_KEY_EXCHANGE_ECDHE_PSK_ENABLED  // off

// ---- crypto asymetrique : ECP P-256 + ECDSA (signature) + ECDH (echange) ----
#define MBEDTLS_BIGNUM_C
#define MBEDTLS_ECP_C
#define MBEDTLS_ECP_DP_SECP256R1_ENABLED
//#define MBEDTLS_ECP_DP_SECP384R1_ENABLED        // off
#define MBEDTLS_ECDH_C
#define MBEDTLS_ECDSA_C
//#define MBEDTLS_ECJPAKE_C                       // off
//#define MBEDTLS_RSA_C                           // off
#define MBEDTLS_ASN1_PARSE_C
#define MBEDTLS_ASN1_WRITE_C      // signe ECDSA -> encode la signature en DER

// ---- X.509 / PK (parse du cert + cle DER embarques) ----
#define MBEDTLS_X509_USE_C
#define MBEDTLS_X509_CRT_PARSE_C
//#define MBEDTLS_X509_CRT_WRITE_C    // off
#define MBEDTLS_PK_C
#define MBEDTLS_PK_PARSE_C
//#define MBEDTLS_PK_WRITE_C          // off
//#define MBEDTLS_PEM_PARSE_C         // off : DER embarque, pas de PEM
//#define MBEDTLS_BASE64_C            // off
#define MBEDTLS_OID_C

// ---- chiffrement de record : AES-128-GCM ----
#define MBEDTLS_CIPHER_C
#define MBEDTLS_AES_C
#define MBEDTLS_GCM_C
//#define MBEDTLS_CCM_C               // off
//#define MBEDTLS_CCM_ALT             // off
//#define MBEDTLS_CAMELLIA_C          // off
//#define MBEDTLS_DES_C               // off
//#define MBEDTLS_ARC4_C              // off
//#define MBEDTLS_CHACHA20_C / MBEDTLS_POLY1305_C / MBEDTLS_CHACHAPOLY_C  // off

// ---- hash / PRF ----
#define MBEDTLS_MD_C
#define MBEDTLS_SHA256_C
//#define MBEDTLS_SHA512_C            // off (sinon suite ...-SHA384 dispo, plus gros)
//#define MBEDTLS_SHA1_C              // off
//#define MBEDTLS_MD5_C / RIPEMD160_C // off
// SHA256 hardware RP2040 (pico_sha256 via pico_mbedtls) :
//#define MBEDTLS_SHA256_ALT          // laisse OFF par securite (accel HW non teste ici)

// ---- alea : ctr_drbg + source hardware (pico_rand) ----
#define MBEDTLS_ENTROPY_C
#define MBEDTLS_NO_PLATFORM_ENTROPY
#define MBEDTLS_ENTROPY_HARDWARE_ALT
#define MBEDTLS_CTR_DRBG_C
//#define MBEDTLS_HMAC_DRBG_C         // off
//#define MBEDTLS_TIMING_C            // off (pas de DTLS)
//#define MBEDTLS_HAVEGE_C            // off

// ---- tailles de buffers SSL (RAM) ----
#define MBEDTLS_SSL_IN_CONTENT_LEN   2048
#define MBEDTLS_SSL_OUT_CONTENT_LEN  2048
//#define MBEDTLS_SSL_VARIABLE_BUFFER_LENGTH  // off

// ---- divers ----
#define MBEDTLS_PLATFORM_C            // platform.h -> <limits.h> (INT_MAX dans oid.c) ; calloc/free newlib par defaut
//#define MBEDTLS_PLATFORM_MEMORY     // off : mbedTLS sur le tas newlib, PAS sur le heap lwIP (MEM_SIZE)
//#define MBEDTLS_DEBUG_C             // off
//#define MBEDTLS_ERROR_C             // off
//#define MBEDTLS_VERSION_C           // off
//#define MBEDTLS_NET_C               // off : bio sur altcp, pas de sockets
//#define MBEDTLS_PSA_CRYPTO_C        // off (mbedTLS 2.28 legacy)

#endif // MBEDTLS_CONFIG_H
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
