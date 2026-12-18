package com.astrarover.app

/*
 * UsbRelay.kt — service Android du lien CÂBLE  (NOUVEAU fichier)
 * =============================================================
 * Rôle : le téléphone embarqué devient une passerelle USB pour le rover.
 *
 *      PC  --Tailscale-->  téléphone:19090  --câble USB (CDC)-->  rover Pico W
 *
 *  - écoute un TCP 19090 (toutes interfaces : Tailscale 100.x + localhost) ;
 *  - ouvre le port CDC du rover en USB host (usb-serial-for-android) ;
 *  - recopie dans les deux sens, ligne par ligne :
 *        CDC -> TCP   (ok auth, pong, status..., warn..., tl ...)
 *        TCP -> CDC   (stop, move ...)
 *  - multi-clients : UN seul a le droit d'écrire (le premier), les autres
 *    sont en LECTURE SEULE (flux miroir + `@err readonly` sur toute commande) ;
 *  - stop de sécurité : envoyé au CDC à chaque ouverture du port, à la perte
 *    du client actif, et à l'arrêt du service (le CDC n'a AUCUNE auth : voir
 *    CONNEXION_CABLE.md §Sécurité) ;
 *  - reconnexion : BroadcastReceiver USB attach/detach + boucle de réouverture
 *    toutes les secondes ; les clients sont prévenus (`@cdc up|down`) ;
 *  - timeouts : client muet > 20 s fermé, écritures CDC bornées à 1 s, lecture
 *    CDC bornée à 200 ms (permet de vérifier `actif` et de détecter le débranchage).
 *
 * Protocole (lignes '\n') — le client de référence est app/rover_usb_relay.py :
 *     téléphone -> client :  @ready proto=1 cdc=<chemin|none>   (à l'accept)
 *                            @pong                             (réponse à @ping)
 *                            @cdc up | @cdc down               (état du port)
 *                            @readonly                         (rôle)
 *                            @err <raison>                     (erreur)
 *                            <lignes du CDC telles quelles>
 *     client -> téléphone :  @ping  (keepalive, réponse @pong)
 *                            @whoami, @reset (rouvre le port)
 *                            <ligne rover telle quelle>  -> écrite sur le CDC
 *     Le préfixe '@' est réservé : jamais écrit sur le CDC, et le firmware
 *     n'en produit jamais (ok/err/status/tl/pt/warn/hello uniquement).
 *
 * ---------------------------------------------------------------------------
 * DÉPENDANCE GRADLE À AJOUTER (ce fichier ne modifie PAS build.gradle) :
 *
 *   // android/app/build.gradle  ->  dependencies { ... }
 *   implementation 'com.github.mik3y:usb-serial-for-android:3.8.1'
 *
 *   // android/settings.gradle  ->  dependencyResolutionManagement { repositories { ... } }
 *   maven { url 'https://jitpack.io' }
 *
 *   // android/app/src/main/AndroidManifest.xml, DANS <manifest>
 *   <uses-feature android:name="android.hardware.usb.host" android:required="false" />
 *   <uses-permission android:name="android.permission.FOREGROUND_SERVICE_DATA_SYNC" />
 *
 *   // ... et DANS <application>, à côté de .CamService
 *   <service
 *       android:name=".UsbRelay"
 *       android:exported="false"
 *       android:foregroundServiceType="dataSync" />
 *
 *   minSdk 24 suffit (la lib demande 17). Aucune permission dangereuse : la
 *   permission USB est accordée par l'utilisateur au branchement (dialogue
 *   système), pas dans le manifeste.
 *
 * Démarrage (MainActivity inchangée) :
 *     UsbRelay.demarrer(this)     // startForegroundService
 *     UsbRelay.arreter(this)      // stopService
 * ou en debug :
 *     adb shell am start-foreground-service -n com.astrarover.app/.UsbRelay
 * ---------------------------------------------------------------------------
 */

import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.app.Service
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.content.pm.ServiceInfo
import android.hardware.usb.UsbDevice
import android.hardware.usb.UsbManager
import android.os.Build
import android.os.IBinder
import android.os.PowerManager
import android.os.SystemClock
import android.util.Log
import com.hoho.android.usbserial.driver.UsbSerialDriver
import com.hoho.android.usbserial.driver.UsbSerialPort
import com.hoho.android.usbserial.driver.UsbSerialProber
import java.io.InputStream
import java.io.OutputStream
import java.net.InetSocketAddress
import java.net.ServerSocket
import java.net.Socket
import java.net.SocketTimeoutException
import java.util.concurrent.CopyOnWriteArrayList
import java.util.concurrent.LinkedBlockingQueue
import java.util.concurrent.TimeUnit
import kotlin.concurrent.thread

class UsbRelay : Service() {

    companion object {
        private const val TAG = "UsbRelay"

        /** port d'écoute TCP (le relais PC vise <ip-tailscale-du-tel>:19090) */
        const val PORT_TCP = 19090

        /** Raspberry Pi (Pico W) : vendor 0x2E8A, CDC-ACM product 0x000A */
        private const val VENDOR_RPI = 0x2E8A

        private const val ACTION_USB_PERMISSION = "com.astrarover.app.USB_PERMISSION"
        const val ACTION_DEMARRER = "com.astrarover.app.USB_RELAY_START"
        const val ACTION_ARRETER = "com.astrarover.app.USB_RELAY_STOP"

        private const val NOTIF_ID = 2
        private const val CHANNEL = "usbrelay"

        /** au-delà, le client actif est considéré mort (le PC envoie @ping/3 s) */
        private const val TIMEOUT_CLIENT_MS = 20_000L

        /** garde-fou anti-emballement (le CDC du firmware n'a pas de rate-limit) */
        private const val MAX_LIGNES_PAR_S = 200

        /** anti-spam de la demande de permission USB */
        private const val DELAI_DEMANDE_PERMISSION_MS = 3_000L

        // --- état visible depuis l'UI / logcat (pas besoin de binder)
        @Volatile var instance: UsbRelay? = null; private set
        @Volatile var cdcPath: String? = null; private set
        @Volatile var dernierErreur: String? = null; private set
        @Volatile var clientsConnectes: Int = 0; private set
        @Volatile var lignesVersCdc: Long = 0; private set
        @Volatile var octetsDepuisCdc: Long = 0; private set

        fun demarrer(ctx: Context) {
            val i = Intent(ctx, UsbRelay::class.java).setAction(ACTION_DEMARRER)
            try {
                if (Build.VERSION.SDK_INT >= 26) ctx.startForegroundService(i)
                else ctx.startService(i)
            } catch (e: Exception) {
                Log.e(TAG, "démarrage refusé : ${e.message}")
            }
        }

        fun arreter(ctx: Context) {
            try {
                ctx.startService(Intent(ctx, UsbRelay::class.java).setAction(ACTION_ARRETER))
            } catch (e: Exception) {
                try { ctx.stopService(Intent(ctx, UsbRelay::class.java)) } catch (_: Exception) {}
            }
        }
    }

    // ------------------------------------------------------------------ état
    @Volatile private var actif = false
    @Volatile private var port: UsbSerialPort? = null
    @Volatile private var ecrivain: ClientTcp? = null
    @Volatile private var derniereDemandePermission = 0L

    private val clients = CopyOnWriteArrayList<ClientTcp>()
    private val verrouUsb = Any()          // sérialise les écritures sur le CDC
    private val verrouRole = Any()         // attribue le rôle « actif » sans course
    private var serveur: ServerSocket? = null
    private var filUsb: Thread? = null
    private var filTcp: Thread? = null
    private var veille: PowerManager.WakeLock? = null

    // ------------------------------------------------------- client TCP
    private inner class ClientTcp(val sock: Socket, val num: Int, val distant: String) {
        val entree: InputStream = sock.getInputStream()
        private val sortie: OutputStream = sock.getOutputStream()
        private val file = LinkedBlockingQueue<String>(256)
        @Volatile var vivant = true
        @Volatile var roleActif = false
        @Volatile var derniereActivite = SystemClock.elapsedRealtime()
        @Volatile var lignes = 0L
        private var filEcriture: Thread? = null

        fun demarrerEcriture() {
            filEcriture = thread(isDaemon = true, name = "usbrelay-w$num") {
                try {
                    while (vivant) {
                        val ligne = file.poll(500, TimeUnit.MILLISECONDS) ?: continue
                        sortie.write((ligne + "\n").toByteArray())
                        sortie.flush()
                    }
                } catch (e: Exception) {
                    Log.i(TAG, "client $num : écriture terminée (${e.message})")
                }
                fermer()
            }
        }

        /** met la ligne en file ; client trop lent = on jette la plus vieille */
        fun envoyer(ligne: String) {
            if (!vivant) return
            if (!file.offer(ligne)) {
                file.poll()
                file.offer(ligne)
            }
        }

        fun fermer() {
            vivant = false
            try { sock.close() } catch (_: Exception) {}
        }
    }

    // -------------------------------------------------------------- cycle de vie
    override fun onBind(intent: Intent?): IBinder? = null

    override fun onCreate() {
        super.onCreate()
        instance = this
        // même stratégie que CamService : le process doit survivre en arrière-plan
        val nm = getSystemService(NotificationManager::class.java)
        nm.createNotificationChannel(
            NotificationChannel(CHANNEL, "AstraRover lien USB", NotificationManager.IMPORTANCE_LOW)
        )
        val notif = construireNotification("en attente du rover (USB)")
        try {
            if (Build.VERSION.SDK_INT >= 34)
                startForeground(NOTIF_ID, notif, ServiceInfo.FOREGROUND_SERVICE_TYPE_DATA_SYNC)
            else
                startForeground(NOTIF_ID, notif)
        } catch (e: Exception) {
            Log.e(TAG, "startForeground refusé : ${e.message}")
            try { startForeground(NOTIF_ID, notif) } catch (_: Exception) {}
        }
        demanderVeille()
        enregistrerRecepteurUsb()
        actif = true
        filUsb = thread(isDaemon = true, name = "usbrelay-usb") { boucleUsb() }
        filTcp = thread(isDaemon = true, name = "usbrelay-tcp") { boucleTcp() }
        Log.i(TAG, "service démarré, écoute TCP $PORT_TCP")
    }

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        if (intent?.action == ACTION_ARRETER) {
            Log.i(TAG, "arrêt demandé")
            nettoyer()
            stopSelf()
            return START_NOT_STICKY
        }
        return START_STICKY
    }

    override fun onDestroy() {
        Log.i(TAG, "service détruit")
        nettoyer()
        try { unregisterReceiver(recepteurUsb) } catch (_: Exception) {}
        libererVeille()
        instance = null
        super.onDestroy()
    }

    private fun nettoyer() {
        actif = false
        ecrireCdc("stop")               // dernière sécurité avant de tout couper
        try { serveur?.close() } catch (_: Exception) {}
        serveur = null
        for (c in clients) c.fermer()
        clients.clear()
        ecrivain = null
        clientsConnectes = 0
        fermerCdc()
        filUsb?.interrupt()
        filTcp?.interrupt()
    }

    // ---------------------------------------------------------------- USB (CDC)
    private fun ouvrirCdc(): Boolean {
        val manager = getSystemService(Context.USB_SERVICE) as? UsbManager ?: return false
        val pilotes: List<UsbSerialDriver> =
            UsbSerialProber.getDefaultProber().findAllDrivers(manager)
        if (pilotes.isEmpty()) {
            dernierErreur = "aucun périphérique CDC détecté (câble de données ? debug USB ?)"
            return false
        }
        // priorité au Pico W de la Raspberry Pi, sinon le premier CDC trouvé
        val pilote = pilotes.firstOrNull { it.device.vendorId == VENDOR_RPI } ?: pilotes.first()
        val device = pilote.device
        if (!manager.hasPermission(device)) {
            demanderPermission(manager, device)
            dernierErreur = "permission USB en attente d'autorisation"
            return false
        }
        return try {
            val connexion = manager.openDevice(device)
                ?: throw IllegalStateException("openDevice a rendu null (permission perdue ?)")
            val p = pilote.ports.firstOrNull()
                ?: throw IllegalStateException("aucun port série sur ce périphérique")
            p.open(connexion)
            // le CDC du Pico ignore le baud : valeur conventionnelle
            try {
                p.setParameters(115200, 8, UsbSerialPort.STOPBITS_1, UsbSerialPort.PARITY_NONE)
                p.setDTR(true)
                p.setRTS(true)
            } catch (e: Exception) {
                Log.w(TAG, "paramètres série partiels : ${e.message}")
            }
            synchronized(verrouUsb) { port = p }
            cdcPath = "usb:%04x:%04x".format(device.vendorId, device.productId)
            dernierErreur = null
            Log.i(TAG, "CDC ouvert : $cdcPath")
            // SÉCURITÉ : pas d'auth sur le CDC -> on repart toujours d'un état arrêté.
            // 300 ms : laisser la console du firmware se réveiller après l'énumération.
            try { Thread.sleep(300) } catch (_: InterruptedException) {}
            ecrireCdc("stop")
            diffuserControle("@cdc up")
            majNotification("rover connecté ($cdcPath) — écoute $PORT_TCP")
            true
        } catch (e: Exception) {
            dernierErreur = "ouverture CDC impossible : ${e.message}"
            Log.e(TAG, "ouverture CDC impossible", e)
            fermerCdc()
            false
        }
    }

    private fun fermerCdc() {
        val ancien: UsbSerialPort? = synchronized(verrouUsb) {
            val p = port
            port = null
            p
        }
        cdcPath = null
        try { ancien?.close() } catch (_: Exception) {}
    }

    private fun demanderPermission(manager: UsbManager, device: UsbDevice) {
        val now = SystemClock.elapsedRealtime()
        if (now - derniereDemandePermission < DELAI_DEMANDE_PERMISSION_MS) return
        derniereDemandePermission = now
        try {
            // FLAG_IMMUTABLE obligatoire sur API 23+ ; on revérifie hasPermission()
            // à la réception plutôt que de dépendre de EXTRA_PERMISSION_GRANTED.
            val drapeaux = PendingIntent.FLAG_UPDATE_CURRENT or PendingIntent.FLAG_IMMUTABLE
            val pi = PendingIntent.getBroadcast(
                this, 0,
                Intent(ACTION_USB_PERMISSION).setPackage(packageName),
                drapeaux
            )
            manager.requestPermission(device, pi)
            Log.i(TAG, "permission USB demandée pour ${device.deviceName}")
        } catch (e: Exception) {
            dernierErreur = "demande de permission USB impossible : ${e.message}"
            Log.e(TAG, "permission USB", e)
        }
    }

    /** Écrit une ligne sur le CDC. false = port fermé ou écriture impossible. */
    private fun ecrireCdc(ligne: String): Boolean {
        val p = port ?: return false
        return try {
            synchronized(verrouUsb) {
                p.write((ligne + "\n").toByteArray(), 1000)
            }
            lignesVersCdc++
            // jamais de token dans logcat (le PC peut relayer `auth <token>`)
            Log.i(TAG, "CDC <- " + if (ligne.startsWith("auth", true)) "auth ***" else ligne)
            true
        } catch (e: Exception) {
            Log.e(TAG, "écriture CDC impossible : ${e.message}")
            perteCdc("écriture impossible (${e.message})")
            false
        }
    }

    private fun perteCdc(raison: String) {
        if (port == null) {
            cdcPath = null
            return
        }
        dernierErreur = "CDC perdu : $raison"
        Log.w(TAG, "CDC perdu : $raison")
        fermerCdc()
        diffuserControle("@cdc down")
        majNotification("rover débranché — reconnexion automatique")
    }

    // ------------------------------------------------- boucle USB (lecture CDC)
    private fun boucleUsb() {
        while (actif) {
            if (port == null) {
                if (!ouvrirCdc()) {
                    try { Thread.sleep(1000) } catch (_: InterruptedException) { return }
                }
                continue
            }
            val p = port ?: continue
            val tampon = ByteArray(4096)
            val sb = StringBuilder()
            try {
                // read() bloque au plus `timeout` ms : on peut vérifier `actif`
                while (actif && port === p) {
                    val n = p.read(tampon, 200)
                    if (n <= 0) continue
                    octetsDepuisCdc += n
                    for (i in 0 until n) {
                        val c = tampon[i].toInt() and 0xFF
                        when {
                            c == 0x0A -> {                     // '\n'
                                val ligne = sb.toString().trim()
                                sb.setLength(0)
                                if (ligne.isNotEmpty()) diffuserRover(ligne)
                            }
                            c == 0x0D -> {}                    // '\r' ignoré
                            sb.length < 1024 -> sb.append(c.toChar())
                            else -> sb.setLength(0)             // ligne aberrante jetée
                        }
                    }
                }
            } catch (e: Exception) {
                perteCdc("lecture interrompue (${e.message})")
                try { Thread.sleep(500) } catch (_: InterruptedException) { return }
            }
        }
    }

    /** Ligne venue du rover : diffusée TELLE QUELLE à tous les clients. */
    private fun diffuserRover(ligne: String) {
        Log.i(TAG, "CDC -> $ligne")
        for (c in clients) c.envoyer(ligne)
    }

    private fun diffuserControle(ligne: String) {
        for (c in clients) c.envoyer(ligne)
    }

    // ------------------------------------------------------------ boucle TCP
    private fun boucleTcp() {
        val srv: ServerSocket = try {
            ServerSocket().apply {
                reuseAddress = true
                bind(InetSocketAddress(PORT_TCP), 8)   // toutes interfaces : Tailscale + local
                soTimeout = 500
            }
        } catch (e: Exception) {
            dernierErreur = "écoute $PORT_TCP impossible : ${e.message}"
            Log.e(TAG, "écoute TCP impossible", e)
            return
        }
        serveur = srv
        Log.i(TAG, "écoute TCP $PORT_TCP")
        var numero = 0
        while (actif) {
            val s: Socket = try {
                srv.accept()
            } catch (_: SocketTimeoutException) {
                verifierTimeouts()
                continue
            } catch (e: Exception) {
                if (actif) Log.e(TAG, "accept : ${e.message}")
                break
            }
            numero++
            val distant = "${s.inetAddress?.hostAddress ?: "?"}:${s.port}"
            val c = ClientTcp(s, numero, distant)
            try {
                s.tcpNoDelay = true
                s.keepAlive = true
                s.soTimeout = 250
            } catch (_: Exception) {}
            clients.add(c)
            clientsConnectes = clients.size
            c.demarrerEcriture()
            thread(isDaemon = true, name = "usbrelay-r$numero") { servir(c) }
            Log.i(TAG, "client #$numero connecté depuis $distant")
        }
        try { srv.close() } catch (_: Exception) {}
    }

    /** Un seul client actif (le premier) ; les suivants sont en lecture seule. */
    private fun servir(c: ClientTcp) {
        synchronized(verrouRole) {
            if (ecrivain == null) {
                ecrivain = c
                c.roleActif = true
            } else {
                c.roleActif = false
            }
        }
        c.envoyer("@ready proto=1 cdc=${cdcPath ?: "none"}")
        if (!c.roleActif) c.envoyer("@readonly")
        majNotification("${clients.size} client(s) — ${if (cdcPath != null) "CDC ok" else "CDC absent"}")

        val tampon = ByteArray(4096)
        val sb = StringBuilder()
        var fenetreDebut = SystemClock.elapsedRealtime()
        var fenetreLignes = 0
        try {
            while (c.vivant && actif) {
                val n = try {
                    c.entree.read(tampon)
                } catch (_: SocketTimeoutException) {
                    continue
                }
                if (n < 0) break
                if (n == 0) continue
                c.derniereActivite = SystemClock.elapsedRealtime()
                for (i in 0 until n) {
                    val ch = tampon[i].toInt() and 0xFF
                    when {
                        ch == 0x0A -> {
                            val ligne = sb.toString().trim()
                            sb.setLength(0)
                            if (ligne.isNotEmpty()) {
                                // garde-fou : jamais plus de MAX_LIGNES_PAR_S
                                val now = SystemClock.elapsedRealtime()
                                if (now - fenetreDebut > 1000) {
                                    fenetreDebut = now
                                    fenetreLignes = 0
                                }
                                fenetreLignes++
                                if (fenetreLignes > MAX_LIGNES_PAR_S) {
                                    if (fenetreLignes == MAX_LIGNES_PAR_S + 1)
                                        c.envoyer("@err rate_limit")
                                    continue
                                }
                                traiterCommande(c, ligne)
                            }
                        }
                        ch == 0x0D -> {}
                        sb.length < 1024 -> sb.append(ch.toChar())
                        else -> sb.setLength(0)
                    }
                }
            }
        } catch (e: Exception) {
            Log.i(TAG, "client #${c.num} : lecture terminée (${e.message})")
        } finally {
            c.vivant = false
            c.fermer()
            clients.remove(c)
            clientsConnectes = clients.size
            clientParti(c)
        }
    }

    private fun clientParti(c: ClientTcp) {
        Log.i(TAG, "client #${c.num} déconnecté (${c.lignes} ligne(s) envoyées)")
        var etaitActif = false
        synchronized(verrouRole) {
            if (ecrivain === c) {
                ecrivain = null
                etaitActif = true
            }
        }
        if (etaitActif && port != null) {
            // SÉCURITÉ : plus personne ne pilote -> consigne 0 sur le CDC
            ecrireCdc("stop")
            Log.i(TAG, "client actif parti -> stop envoyé au CDC")
        }
        majNotification("${clients.size} client(s) — ${if (cdcPath != null) "CDC ok" else "CDC absent"}")
    }

    private fun traiterCommande(c: ClientTcp, ligne: String) {
        if (ligne.startsWith("@")) {
            when (ligne.substringBefore(' ').lowercase()) {
                "@ping" -> c.envoyer("@pong")
                "@whoami" -> c.envoyer(if (c.roleActif) "@active" else "@readonly")
                "@reset" -> {
                    if (!c.roleActif) {
                        c.envoyer("@err readonly")
                    } else {
                        fermerCdc()                 // la boucle USB rouvrira + stop
                        diffuserControle("@cdc down")
                    }
                }
                else -> c.envoyer("@err unknown_control")
            }
            return
        }
        if (!c.roleActif) {
            c.envoyer("@err readonly")
            return
        }
        if (port == null) {
            c.envoyer("@err cdc_down")
            return
        }
        c.lignes++
        if (!ecrireCdc(ligne)) c.envoyer("@err cdc_down")
    }

    /** Ferme le client actif s'il ne dit plus rien (le PC envoie @ping/3 s). */
    private fun verifierTimeouts() {
        val e = ecrivain ?: return
        val now = SystemClock.elapsedRealtime()
        if (now - e.derniereActivite > TIMEOUT_CLIENT_MS) {
            Log.w(TAG, "client #${e.num} muet depuis ${TIMEOUT_CLIENT_MS / 1000} s -> fermeture")
            e.fermer()
        }
    }

    // ---------------------------------------------------- broadcast USB
    private val recepteurUsb = object : BroadcastReceiver() {
        @Suppress("DEPRECATION")
        override fun onReceive(ctx: Context?, intent: Intent?) {
            val action = intent?.action ?: return
            Log.i(TAG, "broadcast USB : $action")
            when (action) {
                ACTION_USB_PERMISSION -> {
                    val manager = getSystemService(Context.USB_SERVICE) as? UsbManager
                    val device: UsbDevice? = if (Build.VERSION.SDK_INT >= 33)
                        intent.getParcelableExtra(UsbManager.EXTRA_DEVICE, UsbDevice::class.java)
                    else
                        intent.getParcelableExtra(UsbManager.EXTRA_DEVICE)
                    val accorde = device != null && manager?.hasPermission(device) == true
                    Log.i(TAG, "permission USB : ${if (accorde) "accordée" else "refusée"}")
                    if (!accorde) dernierErreur = "permission USB refusée"
                }
                UsbManager.ACTION_USB_DEVICE_DETACHED -> perteCdc("câble débranché")
                UsbManager.ACTION_USB_DEVICE_ATTACHED -> {
                    dernierErreur = null
                    majNotification("rover branché — ouverture du CDC…")
                }
            }
        }
    }

    private fun enregistrerRecepteurUsb() {
        val filtre = IntentFilter().apply {
            addAction(ACTION_USB_PERMISSION)
            addAction(UsbManager.ACTION_USB_DEVICE_ATTACHED)
            addAction(UsbManager.ACTION_USB_DEVICE_DETACHED)
        }
        try {
            if (Build.VERSION.SDK_INT >= 33)
                registerReceiver(recepteurUsb, filtre, Context.RECEIVER_NOT_EXPORTED)
            else
                registerReceiver(recepteurUsb, filtre)
        } catch (e: Exception) {
            Log.e(TAG, "enregistrement du récepteur USB impossible : ${e.message}")
        }
    }

    // ---------------------------------------------------------- confort
    private fun demanderVeille() {
        try {
            val pm = getSystemService(Context.POWER_SERVICE) as PowerManager
            val w = pm.newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "AstraRover:UsbRelay")
            w.setReferenceCounted(false)
            w.acquire(6 * 60 * 60 * 1000L)          // 6 h, renouvelé au redémarrage
            veille = w
        } catch (e: Exception) {
            Log.w(TAG, "wakelock indisponible : ${e.message}")
        }
    }

    private fun libererVeille() {
        try { if (veille?.isHeld == true) veille?.release() } catch (_: Exception) {}
        veille = null
    }

    private fun construireNotification(texte: String): Notification {
        var drapeaux = PendingIntent.FLAG_UPDATE_CURRENT
        if (Build.VERSION.SDK_INT >= 23) drapeaux = drapeaux or PendingIntent.FLAG_IMMUTABLE
        val pi = PendingIntent.getActivity(this, 0, Intent(this, MainActivity::class.java), drapeaux)
        val b = if (Build.VERSION.SDK_INT >= 26)
            Notification.Builder(this, CHANNEL)
        else
            @Suppress("DEPRECATION")
            Notification.Builder(this)
        return b.setContentTitle("AstraRover — lien câble USB")
            .setContentText(texte)
            .setSmallIcon(android.R.drawable.ic_menu_manage)
            .setContentIntent(pi)
            .setOngoing(true)
            .build()
    }

    private fun majNotification(texte: String) {
        try {
            val nm = getSystemService(NotificationManager::class.java)
            nm.notify(NOTIF_ID, construireNotification(texte))
        } catch (_: Exception) {}
    }
}
