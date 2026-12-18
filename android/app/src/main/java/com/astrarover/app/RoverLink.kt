package com.astrarover.app

import kotlinx.coroutines.*
import java.io.BufferedReader
import java.io.InputStreamReader
import java.io.OutputStreamWriter
import java.net.Socket

/**
 * Lien TCP avec le rover (port 4242) : auth token en 1re ligne, commandes texte.
 * Partagé avec le panneau de contrôle (joystick) et le polling status.
 */
class RoverLink(
    private val onState: (connected: Boolean, status: String) -> Unit
) {
    @Volatile var host: String = "10.194.178.52"
    @Volatile var token: String = "ASTRA-CHANGE-ME-7f3d9a2c"
    @Volatile var connected = false; private set

    private var sock: Socket? = null
    private var writer: OutputStreamWriter? = null
    private var reader: BufferedReader? = null
    private val scope = CoroutineScope(Dispatchers.IO + SupervisorJob())
    private var readerJob: Job? = null
    private var pollJob: Job? = null

    fun connect() {
        scope.launch {
            try {
                val s = Socket(host, 4242)
                s.tcpNoDelay = true
                sock = s
                writer = OutputStreamWriter(s.getOutputStream())
                reader = BufferedReader(InputStreamReader(s.getInputStream()))
                sendRaw("auth $token")
                val rep = reader?.readLine()
                connected = (rep == "ok auth")
                onState(connected, if (connected) "connecté $host" else "auth refusée")
                if (connected) {
                    sendRaw("speed 25")
                    readerJob = launch { readLoop() }
                    pollJob = launch { pollLoop() }
                }
            } catch (e: Exception) {
                connected = false
                onState(false, "hors ligne: ${e.message}")
            }
        }
    }

    fun disconnect() {
        try { sendRaw("stop") } catch (_: Exception) {}
        readerJob?.cancel(); pollJob?.cancel()
        try { sock?.close() } catch (_: Exception) {}
        sock = null; connected = false
        onState(false, "déconnecté")
    }

    private fun readLoop() {
        scope.launch {
            try {
                val r = reader ?: return@launch
                while (true) {
                    val line = r.readLine() ?: break
                    if (line.startsWith("warn")) onState(connected, line)
                }
            } catch (_: Exception) {}
            connected = false
            onState(false, "connexion perdue")
        }
    }

    private suspend fun pollLoop() {
        while (connected) {
            delay(2000)
            try { sendRaw("status") } catch (_: Exception) { break }
        }
    }

    fun sendRaw(cmd: String) {
        val w = writer ?: return
        synchronized(w) { w.write(cmd + "\n"); w.flush() }
    }

    /** envoie move à 20 Hz tant que actif ; stop au relâché */
    fun move(vx: Int, vy: Int, w: Int) { if (connected) sendRaw("move $vx $vy $w") }
    fun stop() { if (connected) sendRaw("stop") }
    fun speed(p: Int) { if (connected) sendRaw("speed $p") }
}
