<<<<<<< HEAD
Ã¯Â»Â¿#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""test_robustesse.py ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â PHASE 1 [1.5] : tests de robustesse rÃƒÆ’Ã‚Â©seau du lien PC -> rover.

Deux modes :

  - SIMULATION (dÃƒÆ’Ã‚Â©faut, sans matÃƒÆ’Ã‚Â©riel) : un faux rover TCP local
    (conn_watchdog.MockRover, protocole hello/auth/pong/status fidÃƒÆ’Ã‚Â¨le au
    firmware) subit des pertes scriptÃƒÆ’Ã‚Â©es, de la latence (CGNAT/DERP) et des
    lockouts. On vÃƒÆ’Ã‚Â©rifie contre le vrai watchdog (conn_watchdog.ConnWatchdog) :
      T1  perte WiFi -> reconnexion automatique + heartbeat qui repart
      T2  commande non dangereuse pendant la perte -> file, rejouÃƒÆ’Ã‚Â©e aprÃƒÆ’Ã‚Â¨s reco
          consigne MOTEUR pendant la perte -> refusÃƒÆ’Ã‚Â©e, JAMAIS rejouÃƒÆ’Ã‚Â©e, stop ÃƒÆ’Ã‚Â©mis
      T3  mode --no-queue -> ÃƒÆ’Ã‚Â©chec propre immÃƒÆ’Ã‚Â©diat, rien en file
      T4  latence CGNAT (300 ms) -> lien tenu (pas de fausse dÃƒÆ’Ã‚Â©connexion),
          RTT mesurÃƒÆ’Ã‚Â© au-dessus du seuil
      T5  mauvais token -> err auth, pas de bruteforce (max-retry bornÃƒÆ’Ã‚Â©)
      T6  3 cycles perte/reco -> reconnexions multiples, bilan cohÃƒÆ’Ã‚Â©rent
      T7  lockout batterie (bat_crit) -> 'move' -> 'err lockout' du rover
  - RÃƒÆ’Ã¢â‚¬Â°EL : `py test_robustesse.py --host <IP> [--token ...]` contre le vrai
    rover (TCP 4242, via tailnet/frp/local) :
      R1  hello + auth + 10 ping (RTT min/moy/max/gigue) + status + stop
      R2  perte cÃƒÆ’Ã‚Â´tÃƒÆ’Ã‚Â© client -> le rover accepte un nouveau client (reco auto)

    py tests_robustesse\\test_robustesse.py                 # simulation seule
    py tests_robustesse\\test_robustesse.py --host <IP-TEL-TAILSCALE> --token $ROVER_TOKEN
    py tests_robustesse\\test_robustesse.py --json

Code retour : 0 = tous les tests OK, 1 = au moins un ÃƒÆ’Ã‚Â©chec.
"""

import argparse
import json
import os
import socket
import statistics
import sys
import threading
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'infra', 'pc'))

import conn_watchdog as cw  # noqa: E402  (PoC PHASE1 [1.1])

TOKEN_SIM = 'ASTRA-SET-PROD-TOKEN-HERE'   # placeholder PHASE1 [1.3]

RESULTATS = []


def report(nom, ok, detail=''):
    RESULTATS.append((nom, bool(ok), detail))
    print('%s  %s%s' % ('PASS' if ok else 'FAIL', nom, (' ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Â ' + detail) if detail else ''))


def start_mock(drops=(), latency_ms=0.0, lockout=False, token=TOKEN_SIM):
    m = cw.MockRover(port=0, drops=drops, latency_ms=latency_ms, lockout=lockout, token=token)
    m.start()
    for _ in range(100):
        if m._srv is not None:
            break
        time.sleep(0.05)
    return m


def run_watchdog_async(mock, token=TOKEN_SIM, duration=10.0, heartbeat=0.5,
                       hb_timeout=1.0, queue=True, max_retry=0):
    wd = cw.ConnWatchdog(mock.host, mock.port, token, heartbeat_s=heartbeat,
                         hb_timeout=hb_timeout, backoff_min=0.2, backoff_max=0.8,
                         max_retry=max_retry, queue=queue, logger=None)
    th = threading.Thread(target=wd.run, args=(duration,), daemon=True)
    th.start()
    return wd, th


# --------------------------------------------------------------- tests sim
def t1_reconnexion_auto():
    """Perte WiFi simulÃƒÆ’Ã‚Â©e (fenÃƒÆ’Ã‚Âªtre 2s..7s) -> reco auto, heartbeat repart."""
    mock = start_mock(drops=[(2.0, 5.0)])
    wd, th = run_watchdog_async(mock, duration=14.0)
    th.join(timeout=20)
    mock.shutdown()
    # au moins la co initiale + 1 reco aprÃƒÆ’Ã‚Â¨s la perte
    ok = wd.stats['reconnects'] >= 2 and wd.stats['heartbeats_ok'] >= 3
    # une reco doit survenir peu aprÃƒÆ’Ã‚Â¨s la fin de la perte (t=7s) : event 'connecte' dans [7, 11]
    reco_ok = any(7.0 <= t <= 11.5 and 'connecte' in m for t, m in wd.events)
    dispo = wd.stats.get('dispo_pct', 100.0)
    return ok and reco_ok, 'reconnects=%d hb_ok=%d dispo=%.1f%% reco_apres_perte=%s' % (
        wd.stats['reconnects'], wd.stats['heartbeats_ok'], dispo, reco_ok)


def t2_file_offline_et_pas_de_moteur():
    """Pendant la perte : 'status' -> file puis rejouÃƒÆ’Ã‚Â© ; 'move' -> refusÃƒÆ’Ã‚Â© (jamais rejouÃƒÆ’Ã‚Â©)."""
    mock = start_mock(drops=[(2.0, 5.0)])
    wd, th = run_watchdog_async(mock, duration=12.0)
    time.sleep(4.5)                       # on est sÃƒÆ’Ã‚Â»rement offline (perte 2..7, dÃƒÆ’Ã‚Â©tection ~3.5)
    r_status = wd.submit('status')
    r_move = wd.submit('move 30 0 0')     # consigne moteur hors ligne
    th.join(timeout=18)
    mock.shutdown()
    rec = mock.received
    ok = (r_status == 'queued' and r_move == 'offline_motion'
          and 'status' in rec and 'move 30 0 0' not in rec and 'stop' in rec)
    return ok, "submit: status->%s move->%s | rover a reÃƒÆ’Ã‚Â§u status=%s move=%s stop=%s" % (
        r_status, r_move, 'status' in rec, 'move 30 0 0' in rec, 'stop' in rec)


def t3_echec_propre_sans_file():
    """--no-queue : commande hors ligne = ÃƒÆ’Ã‚Â©chec propre, rien n'est envoyÃƒÆ’Ã‚Â©."""
    mock = start_mock(drops=[(2.0, 5.0)])
    wd, th = run_watchdog_async(mock, duration=11.0, queue=False)
    time.sleep(4.5)
    r = wd.submit('status')
    th.join(timeout=16)
    mock.shutdown()
    ok = r == 'offline' and 'status' not in mock.received and wd.stats['offline_refused'] >= 1
    return ok, 'submit->%s, offline_refused=%d, status reÃƒÆ’Ã‚Â§u par le rover=%s' % (
        r, wd.stats['offline_refused'], 'status' in mock.received)


def t4_latence_cgnat():
    """Latence 300 ms (DERP/CGNAT) : le lien tient si hb-timeout > RTT, RTT mesurÃƒÆ’Ã‚Â©."""
    mock = start_mock(latency_ms=300.0)
    wd, th = run_watchdog_async(mock, duration=6.0, heartbeat=1.0, hb_timeout=3.0)
    th.join(timeout=12)
    mock.shutdown()
    rtt = wd.stats.get('last_rtt_ms') or 0.0
    rtt_max = wd.stats.get('rtt_max_ms') or 0.0
    ok = (wd.stats['reconnects'] == 1          # co initiale seulement, pas de fausse reco
          and wd.stats['heartbeats_ko'] == 0
          and wd.stats['heartbeats_ok'] >= 3
          and rtt_max >= 250.0)
    return ok, 'reconnects=%d hb_ok=%d hb_ko=%d rtt_max=%.0f ms' % (
        wd.stats['reconnects'], wd.stats['heartbeats_ok'], wd.stats['heartbeats_ko'], rtt_max)


def t5_mauvais_token_pas_de_bruteforce():
    """Token faux -> err auth ; le watchdog s'arrÃƒÆ’Ã‚Âªte (max-retry), ne matraque pas."""
    mock = start_mock()
    wd, th = run_watchdog_async(mock, token='MAUVAIS-TOKEN', duration=8.0, max_retry=3)
    th.join(timeout=14)
    mock.shutdown()
    ok = wd.stats['auth_fail'] >= 1 and wd.stats.get('essais', 0) <= 4 \
        and wd.stats['heartbeats_ok'] == 0
    return ok, 'auth_fail=%d essais=%d hb_ok=%d' % (
        wd.stats['auth_fail'], wd.stats.get('essais', 0), wd.stats['heartbeats_ok'])


def t6_cycles_multiples():
    """3 cycles perte/reco : le watchdog tient le coup et se reco ÃƒÆ’Ã‚Â  chaque fois."""
    mock = start_mock(drops=[(2.0, 2.0), (7.0, 2.0), (12.0, 2.0)])
    wd, th = run_watchdog_async(mock, duration=19.0)
    th.join(timeout=25)
    mock.shutdown()
    ok = wd.stats['reconnects'] >= 4 and wd.stats['heartbeats_ok'] >= 5
    return ok, 'reconnects=%d hb_ok=%d dispo=%.1f%%' % (
        wd.stats['reconnects'], wd.stats['heartbeats_ok'], wd.stats.get('dispo_pct', 100.0))


def t7_lockout_batterie():
    """bat_crit actif cÃƒÆ’Ã‚Â´tÃƒÆ’Ã‚Â© rover -> 'move' -> 'err lockout' remontÃƒÆ’Ã‚Â© au client."""
    mock = start_mock(lockout=True)
    wd, th = run_watchdog_async(mock, duration=5.0, heartbeat=1.0, hb_timeout=2.0)
    time.sleep(1.5)
    r = wd.submit('move 10 0 0')
    time.sleep(1.0)
    th.join(timeout=10)
    mock.shutdown()
    err_vue = any('err lockout' in m for _, m in wd.events)
    ok = r == 'sent' and err_vue
    return ok, 'submit->%s, "err lockout" vu=%s' % (r, err_vue)


# --------------------------------------------------------------- tests rÃƒÆ’Ã‚Â©els
def r1_session_complete(host, port, token, timeout):
    c = cw.RoverClient(host, port, token, timeout=timeout)
    ok, rep = c.connect()
    if not ok:
        return False, 'auth: %s' % rep
    rtts = []
    for _ in range(10):
        t = time.time()
        c.send_line('ping')
        if c.recv_line(timeout) != 'pong':
            break
        rtts.append((time.time() - t) * 1000.0)
    c.send_line('status')
    st = c.recv_line(timeout)
    c.send_line('stop')
    time.sleep(0.2)
    c.close()
    if len(rtts) < 10 or not st or not st.startswith('status '):
        return False, 'pings=%d/10 status=%r' % (len(rtts), st)
    if 'lockout=' not in st:
        return False, 'status sans champ lockout: %r' % st
    gigue = statistics.pstdev(rtts) if len(rtts) > 1 else 0.0
    return True, 'RTT moy %.1f ms (min %.1f / max %.1f, gigue %.1f), status OK' % (
        statistics.fmean(rtts), min(rtts), max(rtts), gigue)


def r2_reco_apres_perte_client(host, port, token, timeout):
    """Le client coupe -> le rover accepte un nouveau client (un seul ÃƒÆ’Ã‚Â  la fois)."""
    c1 = cw.RoverClient(host, port, token, timeout=timeout)
    ok1, rep1 = c1.connect()
    if not ok1:
        return False, 'co1: %s' % rep1
    c1.close()                      # perte cÃƒÆ’Ã‚Â´tÃƒÆ’Ã‚Â© client (fin de socket)
    time.sleep(1.0)                 # le rover dÃƒÆ’Ã‚Â©tecte la perte et libÃƒÆ’Ã‚Â¨re cli_pcb
    c2 = cw.RoverClient(host, port, token, timeout=timeout)
    ok2, rep2 = c2.connect()
    if ok2:
        c2.send_line('ping')
        pong = c2.recv_line(timeout)
        c2.close()
        ok2 = (pong == 'pong')
    return ok2, 'co1 ok, aprÃƒÆ’Ã‚Â¨s perte co2 auth=%s' % rep2


# --------------------------------------------------------------- main
def main():
    try:
        sys.stdout.reconfigure(errors='replace')
    except (AttributeError, ValueError):
        pass
    ap = argparse.ArgumentParser(description='Tests de robustesse rÃƒÆ’Ã‚Â©seau Astra-Rover (PHASE1 1.5)')
    ap.add_argument('--host', default=os.environ.get('ROVER_HOST', ''),
                    help='mode RÃƒÆ’Ã¢â‚¬Â°EL contre ce rover (sinon simulation seule)')
    ap.add_argument('--port', type=int, default=int(os.environ.get('ROVER_PORT', 4242)))
    ap.add_argument('--token', default=os.environ.get('ROVER_TOKEN', TOKEN_SIM))
    ap.add_argument('--timeout', type=float, default=5.0)
    ap.add_argument('--json', action='store_true')
    args = ap.parse_args()

    print('=== tests SIMULATION (faux rover local, pertes scriptÃƒÆ’Ã‚Â©es) ===')
    for fn in (t1_reconnexion_auto, t2_file_offline_et_pas_de_moteur,
               t3_echec_propre_sans_file, t4_latence_cgnat,
               t5_mauvais_token_pas_de_bruteforce, t6_cycles_multiples,
               t7_lockout_batterie):
        try:
            ok, detail = fn()
        except Exception as e:  # un test qui plante = FAIL, pas un crash de la suite
            ok, detail = False, 'exception: %r' % e
        report(fn.__name__, ok, detail)

    if args.host:
        print('=== tests RÃƒÆ’Ã¢â‚¬Â°EL %s:%d ===' % (args.host, args.port))
        try:
            ok, detail = r1_session_complete(args.host, args.port, args.token, args.timeout)
        except (OSError, socket.timeout) as e:
            ok, detail = False, 'connexion: %r' % e
        report('R1 session complÃƒÆ’Ã‚Â¨te (auth/ping/status/stop)', ok, detail)
        try:
            ok, detail = r2_reco_apres_perte_client(args.host, args.port, args.token, args.timeout)
        except (OSError, socket.timeout) as e:
            ok, detail = False, 'connexion: %r' % e
        report('R2 reconnexion aprÃƒÆ’Ã‚Â¨s perte client', ok, detail)
    else:
        print('(mode rÃƒÆ’Ã‚Â©el non demandÃƒÆ’Ã‚Â© : --host absent -> R1/R2 sautÃƒÆ’Ã‚Â©s)')

    n_ok = sum(1 for _, ok, _ in RESULTATS if ok)
    print('=== bilan : %d/%d tests OK ===' % (n_ok, len(RESULTATS)))
    if args.json:
        print(json.dumps([{'test': n, 'ok': o, 'detail': d} for n, o, d in RESULTATS],
                         indent=2, ensure_ascii=False))
    return 0 if n_ok == len(RESULTATS) else 1


if __name__ == '__main__':
    sys.exit(main())
=======
#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""test_robustesse.py Ã¢â‚¬â€ PHASE 1 [1.5] : tests de robustesse rÃƒÂ©seau du lien PC -> rover.

Deux modes :

  - SIMULATION (dÃƒÂ©faut, sans matÃƒÂ©riel) : un faux rover TCP local
    (conn_watchdog.MockRover, protocole hello/auth/pong/status fidÃƒÂ¨le au
    firmware) subit des pertes scriptÃƒÂ©es, de la latence (CGNAT/DERP) et des
    lockouts. On vÃƒÂ©rifie contre le vrai watchdog (conn_watchdog.ConnWatchdog) :
      T1  perte WiFi -> reconnexion automatique + heartbeat qui repart
      T2  commande non dangereuse pendant la perte -> file, rejouÃƒÂ©e aprÃƒÂ¨s reco
          consigne MOTEUR pendant la perte -> refusÃƒÂ©e, JAMAIS rejouÃƒÂ©e, stop ÃƒÂ©mis
      T3  mode --no-queue -> ÃƒÂ©chec propre immÃƒÂ©diat, rien en file
      T4  latence CGNAT (300 ms) -> lien tenu (pas de fausse dÃƒÂ©connexion),
          RTT mesurÃƒÂ© au-dessus du seuil
      T5  mauvais token -> err auth, pas de bruteforce (max-retry bornÃƒÂ©)
      T6  3 cycles perte/reco -> reconnexions multiples, bilan cohÃƒÂ©rent
      T7  lockout batterie (bat_crit) -> 'move' -> 'err lockout' du rover
  - RÃƒâ€°EL : `py test_robustesse.py --host <IP> [--token ...]` contre le vrai
    rover (TCP 4242, via tailnet/frp/local) :
      R1  hello + auth + 10 ping (RTT min/moy/max/gigue) + status + stop
      R2  perte cÃƒÂ´tÃƒÂ© client -> le rover accepte un nouveau client (reco auto)

    py tests_robustesse\\test_robustesse.py                 # simulation seule
    py tests_robustesse\\test_robustesse.py --host <IP-TEL-TAILSCALE> --token $ROVER_TOKEN
    py tests_robustesse\\test_robustesse.py --json

Code retour : 0 = tous les tests OK, 1 = au moins un ÃƒÂ©chec.
"""

import argparse
import json
import os
import socket
import statistics
import sys
import threading
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'infra', 'pc'))

import conn_watchdog as cw  # noqa: E402  (PoC PHASE1 [1.1])

TOKEN_SIM = 'ASTRA-SET-PROD-TOKEN-HERE'   # placeholder PHASE1 [1.3]

RESULTATS = []


def report(nom, ok, detail=''):
    RESULTATS.append((nom, bool(ok), detail))
    print('%s  %s%s' % ('PASS' if ok else 'FAIL', nom, (' Ã¢â‚¬â€ ' + detail) if detail else ''))


def start_mock(drops=(), latency_ms=0.0, lockout=False, token=TOKEN_SIM):
    m = cw.MockRover(port=0, drops=drops, latency_ms=latency_ms, lockout=lockout, token=token)
    m.start()
    for _ in range(100):
        if m._srv is not None:
            break
        time.sleep(0.05)
    return m


def run_watchdog_async(mock, token=TOKEN_SIM, duration=10.0, heartbeat=0.5,
                       hb_timeout=1.0, queue=True, max_retry=0):
    wd = cw.ConnWatchdog(mock.host, mock.port, token, heartbeat_s=heartbeat,
                         hb_timeout=hb_timeout, backoff_min=0.2, backoff_max=0.8,
                         max_retry=max_retry, queue=queue, logger=None)
    th = threading.Thread(target=wd.run, args=(duration,), daemon=True)
    th.start()
    return wd, th


# --------------------------------------------------------------- tests sim
def t1_reconnexion_auto():
    """Perte WiFi simulÃƒÂ©e (fenÃƒÂªtre 2s..7s) -> reco auto, heartbeat repart."""
    mock = start_mock(drops=[(2.0, 5.0)])
    wd, th = run_watchdog_async(mock, duration=14.0)
    th.join(timeout=20)
    mock.shutdown()
    # au moins la co initiale + 1 reco aprÃƒÂ¨s la perte
    ok = wd.stats['reconnects'] >= 2 and wd.stats['heartbeats_ok'] >= 3
    # une reco doit survenir peu aprÃƒÂ¨s la fin de la perte (t=7s) : event 'connecte' dans [7, 11]
    reco_ok = any(7.0 <= t <= 11.5 and 'connecte' in m for t, m in wd.events)
    dispo = wd.stats.get('dispo_pct', 100.0)
    return ok and reco_ok, 'reconnects=%d hb_ok=%d dispo=%.1f%% reco_apres_perte=%s' % (
        wd.stats['reconnects'], wd.stats['heartbeats_ok'], dispo, reco_ok)


def t2_file_offline_et_pas_de_moteur():
    """Pendant la perte : 'status' -> file puis rejouÃƒÂ© ; 'move' -> refusÃƒÂ© (jamais rejouÃƒÂ©)."""
    mock = start_mock(drops=[(2.0, 5.0)])
    wd, th = run_watchdog_async(mock, duration=12.0)
    time.sleep(4.5)                       # on est sÃƒÂ»rement offline (perte 2..7, dÃƒÂ©tection ~3.5)
    r_status = wd.submit('status')
    r_move = wd.submit('move 30 0 0')     # consigne moteur hors ligne
    th.join(timeout=18)
    mock.shutdown()
    rec = mock.received
    ok = (r_status == 'queued' and r_move == 'offline_motion'
          and 'status' in rec and 'move 30 0 0' not in rec and 'stop' in rec)
    return ok, "submit: status->%s move->%s | rover a reÃƒÂ§u status=%s move=%s stop=%s" % (
        r_status, r_move, 'status' in rec, 'move 30 0 0' in rec, 'stop' in rec)


def t3_echec_propre_sans_file():
    """--no-queue : commande hors ligne = ÃƒÂ©chec propre, rien n'est envoyÃƒÂ©."""
    mock = start_mock(drops=[(2.0, 5.0)])
    wd, th = run_watchdog_async(mock, duration=11.0, queue=False)
    time.sleep(4.5)
    r = wd.submit('status')
    th.join(timeout=16)
    mock.shutdown()
    ok = r == 'offline' and 'status' not in mock.received and wd.stats['offline_refused'] >= 1
    return ok, 'submit->%s, offline_refused=%d, status reÃƒÂ§u par le rover=%s' % (
        r, wd.stats['offline_refused'], 'status' in mock.received)


def t4_latence_cgnat():
    """Latence 300 ms (DERP/CGNAT) : le lien tient si hb-timeout > RTT, RTT mesurÃƒÂ©."""
    mock = start_mock(latency_ms=300.0)
    wd, th = run_watchdog_async(mock, duration=6.0, heartbeat=1.0, hb_timeout=3.0)
    th.join(timeout=12)
    mock.shutdown()
    rtt = wd.stats.get('last_rtt_ms') or 0.0
    rtt_max = wd.stats.get('rtt_max_ms') or 0.0
    ok = (wd.stats['reconnects'] == 1          # co initiale seulement, pas de fausse reco
          and wd.stats['heartbeats_ko'] == 0
          and wd.stats['heartbeats_ok'] >= 3
          and rtt_max >= 250.0)
    return ok, 'reconnects=%d hb_ok=%d hb_ko=%d rtt_max=%.0f ms' % (
        wd.stats['reconnects'], wd.stats['heartbeats_ok'], wd.stats['heartbeats_ko'], rtt_max)


def t5_mauvais_token_pas_de_bruteforce():
    """Token faux -> err auth ; le watchdog s'arrÃƒÂªte (max-retry), ne matraque pas."""
    mock = start_mock()
    wd, th = run_watchdog_async(mock, token='MAUVAIS-TOKEN', duration=8.0, max_retry=3)
    th.join(timeout=14)
    mock.shutdown()
    ok = wd.stats['auth_fail'] >= 1 and wd.stats.get('essais', 0) <= 4 \
        and wd.stats['heartbeats_ok'] == 0
    return ok, 'auth_fail=%d essais=%d hb_ok=%d' % (
        wd.stats['auth_fail'], wd.stats.get('essais', 0), wd.stats['heartbeats_ok'])


def t6_cycles_multiples():
    """3 cycles perte/reco : le watchdog tient le coup et se reco ÃƒÂ  chaque fois."""
    mock = start_mock(drops=[(2.0, 2.0), (7.0, 2.0), (12.0, 2.0)])
    wd, th = run_watchdog_async(mock, duration=19.0)
    th.join(timeout=25)
    mock.shutdown()
    ok = wd.stats['reconnects'] >= 4 and wd.stats['heartbeats_ok'] >= 5
    return ok, 'reconnects=%d hb_ok=%d dispo=%.1f%%' % (
        wd.stats['reconnects'], wd.stats['heartbeats_ok'], wd.stats.get('dispo_pct', 100.0))


def t7_lockout_batterie():
    """bat_crit actif cÃƒÂ´tÃƒÂ© rover -> 'move' -> 'err lockout' remontÃƒÂ© au client."""
    mock = start_mock(lockout=True)
    wd, th = run_watchdog_async(mock, duration=5.0, heartbeat=1.0, hb_timeout=2.0)
    time.sleep(1.5)
    r = wd.submit('move 10 0 0')
    time.sleep(1.0)
    th.join(timeout=10)
    mock.shutdown()
    err_vue = any('err lockout' in m for _, m in wd.events)
    ok = r == 'sent' and err_vue
    return ok, 'submit->%s, "err lockout" vu=%s' % (r, err_vue)


# --------------------------------------------------------------- tests rÃƒÂ©els
def r1_session_complete(host, port, token, timeout):
    c = cw.RoverClient(host, port, token, timeout=timeout)
    ok, rep = c.connect()
    if not ok:
        return False, 'auth: %s' % rep
    rtts = []
    for _ in range(10):
        t = time.time()
        c.send_line('ping')
        if c.recv_line(timeout) != 'pong':
            break
        rtts.append((time.time() - t) * 1000.0)
    c.send_line('status')
    st = c.recv_line(timeout)
    c.send_line('stop')
    time.sleep(0.2)
    c.close()
    if len(rtts) < 10 or not st or not st.startswith('status '):
        return False, 'pings=%d/10 status=%r' % (len(rtts), st)
    if 'lockout=' not in st:
        return False, 'status sans champ lockout: %r' % st
    gigue = statistics.pstdev(rtts) if len(rtts) > 1 else 0.0
    return True, 'RTT moy %.1f ms (min %.1f / max %.1f, gigue %.1f), status OK' % (
        statistics.fmean(rtts), min(rtts), max(rtts), gigue)


def r2_reco_apres_perte_client(host, port, token, timeout):
    """Le client coupe -> le rover accepte un nouveau client (un seul ÃƒÂ  la fois)."""
    c1 = cw.RoverClient(host, port, token, timeout=timeout)
    ok1, rep1 = c1.connect()
    if not ok1:
        return False, 'co1: %s' % rep1
    c1.close()                      # perte cÃƒÂ´tÃƒÂ© client (fin de socket)
    time.sleep(1.0)                 # le rover dÃƒÂ©tecte la perte et libÃƒÂ¨re cli_pcb
    c2 = cw.RoverClient(host, port, token, timeout=timeout)
    ok2, rep2 = c2.connect()
    if ok2:
        c2.send_line('ping')
        pong = c2.recv_line(timeout)
        c2.close()
        ok2 = (pong == 'pong')
    return ok2, 'co1 ok, aprÃƒÂ¨s perte co2 auth=%s' % rep2


# --------------------------------------------------------------- main
def main():
    try:
        sys.stdout.reconfigure(errors='replace')
    except (AttributeError, ValueError):
        pass
    ap = argparse.ArgumentParser(description='Tests de robustesse rÃƒÂ©seau Astra-Rover (PHASE1 1.5)')
    ap.add_argument('--host', default=os.environ.get('ROVER_HOST', ''),
                    help='mode RÃƒâ€°EL contre ce rover (sinon simulation seule)')
    ap.add_argument('--port', type=int, default=int(os.environ.get('ROVER_PORT', 4242)))
    ap.add_argument('--token', default=os.environ.get('ROVER_TOKEN', TOKEN_SIM))
    ap.add_argument('--timeout', type=float, default=5.0)
    ap.add_argument('--json', action='store_true')
    args = ap.parse_args()

    print('=== tests SIMULATION (faux rover local, pertes scriptÃƒÂ©es) ===')
    for fn in (t1_reconnexion_auto, t2_file_offline_et_pas_de_moteur,
               t3_echec_propre_sans_file, t4_latence_cgnat,
               t5_mauvais_token_pas_de_bruteforce, t6_cycles_multiples,
               t7_lockout_batterie):
        try:
            ok, detail = fn()
        except Exception as e:  # un test qui plante = FAIL, pas un crash de la suite
            ok, detail = False, 'exception: %r' % e
        report(fn.__name__, ok, detail)

    if args.host:
        print('=== tests RÃƒâ€°EL %s:%d ===' % (args.host, args.port))
        try:
            ok, detail = r1_session_complete(args.host, args.port, args.token, args.timeout)
        except (OSError, socket.timeout) as e:
            ok, detail = False, 'connexion: %r' % e
        report('R1 session complÃƒÂ¨te (auth/ping/status/stop)', ok, detail)
        try:
            ok, detail = r2_reco_apres_perte_client(args.host, args.port, args.token, args.timeout)
        except (OSError, socket.timeout) as e:
            ok, detail = False, 'connexion: %r' % e
        report('R2 reconnexion aprÃƒÂ¨s perte client', ok, detail)
    else:
        print('(mode rÃƒÂ©el non demandÃƒÂ© : --host absent -> R1/R2 sautÃƒÂ©s)')

    n_ok = sum(1 for _, ok, _ in RESULTATS if ok)
    print('=== bilan : %d/%d tests OK ===' % (n_ok, len(RESULTATS)))
    if args.json:
        print(json.dumps([{'test': n, 'ok': o, 'detail': d} for n, o, d in RESULTATS],
                         indent=2, ensure_ascii=False))
    return 0 if n_ok == len(RESULTATS) else 1


if __name__ == '__main__':
    sys.exit(main())
>>>>>>> f9053e0306bd135bc4ab2a811777117d8c86c7c8
