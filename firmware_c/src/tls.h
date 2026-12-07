<<<<<<< HEAD
// tls.h â€” canal de controle CHIFFRE optionnel (option CMake ROVER_TLS=ON).
// Serveur TLS 4243 (altcp_tls + mbedTLS) A COTE du 4242 plain (jamais de
// remplacement : compat OTA frp + appli). Protocole identique : lignes texte
// '\n', 1re ligne "auth <token>", meme parser (cmd_handle_line, SRC_TLS),
// meme rate-limit/lockout partages (net.c). Certificat + cle prive auto-signes
// embarques en DER (tls_cert.h, tools/gen_cert.py, CN=astra-rover, 10 ans).
//
// Handshake mbedTLS en NO_SYS=1, meme pattern que lwIP : il progresse dans les
// callbacks recv altcp (mbedtls_ssl_handshake dans altcp_mbedtls_lower_recv_process)
// et via le poll lwIP pompe par cyw43_arch_poll() (sys_check_timeouts) â€” on pose
// juste altcp_poll(.., interval) sur la connexion pour enregistrer le poll lower.
//
// REGLES lwIP identiques au port 4242 : jamais d' altcp_write/output dans un
// callback -> send_line empile dans une fifo, tls_poll() vide dans la boucle
// principale. Aucun busy-wait bloquant dans un callback.
//
// Tout le contenu est compile uniquement si ROVER_TLS=1 (sinon fichier vide).
#pragma once
#include "config.h"

#if ROVER_TLS

void tls_srv_init(void);        // cree le listener altcp_tls port TLS_PORT (retry via tls_poll)
void tls_poll(void);            // boucle principale core0 : flush fifo TX, drop auth, zombie, ota_pre
int  tls_is_connected(void);    // 1 si un client TLS est connecte (handshake OK ou en cours)
void tls_send_line(const char *s);  // empile une reponse vers le client TLS (jamais d' altcp_write en callback)

#endif // ROVER_TLS
=======
// tls.h â€” canal de controle CHIFFRE optionnel (option CMake ROVER_TLS=ON).
// Serveur TLS 4243 (altcp_tls + mbedTLS) A COTE du 4242 plain (jamais de
// remplacement : compat OTA frp + appli). Protocole identique : lignes texte
// '\n', 1re ligne "auth <token>", meme parser (cmd_handle_line, SRC_TLS),
// meme rate-limit/lockout partages (net.c). Certificat + cle prive auto-signes
// embarques en DER (tls_cert.h, tools/gen_cert.py, CN=astra-rover, 10 ans).
//
// Handshake mbedTLS en NO_SYS=1, meme pattern que lwIP : il progresse dans les
// callbacks recv altcp (mbedtls_ssl_handshake dans altcp_mbedtls_lower_recv_process)
// et via le poll lwIP pompe par cyw43_arch_poll() (sys_check_timeouts) â€” on pose
// juste altcp_poll(.., interval) sur la connexion pour enregistrer le poll lower.
//
// REGLES lwIP identiques au port 4242 : jamais d' altcp_write/output dans un
// callback -> send_line empile dans une fifo, tls_poll() vide dans la boucle
// principale. Aucun busy-wait bloquant dans un callback.
//
// Tout le contenu est compile uniquement si ROVER_TLS=1 (sinon fichier vide).
#pragma once
#include "config.h"

#if ROVER_TLS

void tls_srv_init(void);        // cree le listener altcp_tls port TLS_PORT (retry via tls_poll)
void tls_poll(void);            // boucle principale core0 : flush fifo TX, drop auth, zombie, ota_pre
int  tls_is_connected(void);    // 1 si un client TLS est connecte (handshake OK ou en cours)
void tls_send_line(const char *s);  // empile une reponse vers le client TLS (jamais d' altcp_write en callback)

#endif // ROVER_TLS
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
