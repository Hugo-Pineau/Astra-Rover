<<<<<<< HEAD
// httpd_min.h â€” mini serveur HTTP raw lwIP sur port 8080 (NO_SYS=1, mode poll).
//
// Meme pattern que net.c : pcb listen + callbacks sur core0 via cyw43_arch_poll(),
// AUCUN tcp_write/tcp_output dans un callback (les reponses passent par un ring TX
// vide par httpd_min_pump() dans la boucle principale). Un seul client HTTP a la
// fois (le nouveau remplace l'ancien, comme cli_pcb).
//
// Auth : chaque requete doit contenir ?token=<cfg.rover_token> (403 sinon).
#pragma once

void httpd_min_init(void);    // listen HTTP_PORT (re-essai gere par httpd_min_pump)
void httpd_min_pump(void);    // a appeler a chaque tour de la boucle principale core0
void httpd_min_reset(void);   // ferme listen + client (hard recover CYW43, avant deinit)
=======
// httpd_min.h â€” mini serveur HTTP raw lwIP sur port 8080 (NO_SYS=1, mode poll).
//
// Meme pattern que net.c : pcb listen + callbacks sur core0 via cyw43_arch_poll(),
// AUCUN tcp_write/tcp_output dans un callback (les reponses passent par un ring TX
// vide par httpd_min_pump() dans la boucle principale). Un seul client HTTP a la
// fois (le nouveau remplace l'ancien, comme cli_pcb).
//
// Auth : chaque requete doit contenir ?token=<cfg.rover_token> (403 sinon).
#pragma once

void httpd_min_init(void);    // listen HTTP_PORT (re-essai gere par httpd_min_pump)
void httpd_min_pump(void);    // a appeler a chaque tour de la boucle principale core0
void httpd_min_reset(void);   // ferme listen + client (hard recover CYW43, avant deinit)
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
