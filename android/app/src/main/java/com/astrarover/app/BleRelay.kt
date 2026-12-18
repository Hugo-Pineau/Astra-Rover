package com.astrarover.app

/*
 * BleRelay.kt — service Android du lien BLE  (NOUVEAU fichier)
 * ==========================================================
 * Rôle : le téléphone embarqué devient une passerelle BLE pour le rover.
 * Pendant BLE du lien câble (UsbRelay.kt) : plus de câble USB, le téléphone
 * parle au rover en Bluetooth Low Energy (Nordic UART Service).
 *
 *      PC  --Tailscale-->  téléphone:19091  --BLE NUS (MTU 247)-->  rover Pico W
 *
 *  - scan BLE, connexion au périphérique « AstraRover » (NUS du firmware) ;
 *  - requestMtu(247) puis découverte des services (RX write / TX notify) ;
 *  - auth token OBLIGATOIRE (le canal BLE du firmware exige `auth <token>` en
 *    1re ligne, même règle que TCP : SRC_BLE — le BLE est sniffable à ~10 m).
 *    Le token vient des SharedPreferences (« rover » / « token », la même
 *    valeur que MainActivity/RoverLink) et est MASQUÉ dans logcat ;
 *  - écoute un TCP 19091 (toutes interfaces : Tailscale 100.x + localhost) ;
 *  - recopie dans les deux sens, ligne par ligne :
 *        BLE -> TCP   (hello, ok auth, pong, status..., tl ..., warn...)
 *        TCP -> BLE   (stop, move ...) avec fragmentation en tranches de
 *                     (mtu-3) octets — 244 o avec MTU 247
 *  - multi-clients : UN seul a le droit d'écrire (le premier), les autres
 *    sont en LECTURE SEULE (flux miroir + `@err readonly` sur toute commande) ;
 *  - stop de sécurité : envoyé au NUS après chaque auth réussie ((re)connexion) ;
 *    le firmware coupe DE LUI-MÊME les moteurs à la déconnexion BLE s'il ne
 *    reste aucun autre client (ble.c) — double filet ;
 *  - reconnexion BLE automatique avec backoff (1 s → 15 s max) : scan -> GATT
 *    -> MTU -> services -> notify -> auth ;
 *  - watchdog : si aucune notification pendant 5 s, sonde `ping` ; si aucun
 *    `pong` en 5 s, le lien GATT est cassé -> déconnexion -> reconnexion ;
 *  - `stop` est prioritaire : il saute la file d'écriture SAUF au milieu
 *    d'une ligne en cours de fragmentation (jamais de trame corrompue) ;
 *  - timeouts : client TCP muet > 20 s fermé, garde-fou 200 lignes/s.
 *
 * Protocole (lignes '\n') — le client de référence est app/rover_ble_relay.py :
 *     téléphone -> client :  @ready proto=1 ble=<up|none>     (à l'accept)
 *                            @pong                           (réponse à @ping)
 *                            @ble up | @ble down             (état du lien GATT)
 *                            @readonly                       (rôle)
 *                            @err <raison>                   (erreur)
 *                            <lignes du NUS telles quelles>
 *     client -> téléphone :  @ping  (keepalive, réponse @pong)
 *                            @whoami, @reset (force une reconnexion BLE)
 *                            <ligne rover telle quelle>  -> write sur RX NUS
 *     Le préfixe '@' est réservé : jamais écrit sur le NUS, et le firmware
 *     n'en produit jamais (ok/err/status/tl/pt/warn/hello uniquement).
 *
 * UUID (ble.c / ble_nus.gatt du firmware) :
 *     Service NUS  6E400001-B5A3-F393-E0A9-E50E24DCCA9E
 *     RX (write)   6E400002-B5A3-F393-E0A9-E50E24DCCA9E
 *     TX (notify)  6E400003-B5A3-F393-E0A9-E50E24DCCA9E
 *     Nom annoncé  "AstraRover"
 *
 * ---------------------------------------------------------------------------
 * CE FICHIER NE MODIFIE NI LE MANIFESTE NI GRADLE — ajouts nécessaires :
 *
 *   // android/app/src/main/AndroidManifest.xml, DANS <manifest> :
 *   <uses-permission android:name="android.permission.BLUETOOTH_SCAN"
 *       android:usesPermissionFlags="neverForLocation" />
 *   <uses-permission android:name="android.permission.BLUETOOTH_CONNECT" />
 *   <uses-permission android:name="android.permission.BLUETOOTH"
 *       android:maxSdkVersion="30" />
 *   <uses-permission android:name="android.permission.BLUETOOTH_ADMIN"
 *       android:maxSdkVersion="30" />
 *   <uses-permission android:name="android.permission.ACCESS_FINE_LOCATION"
 *       android:maxSdkVersion="30" />
 *   <uses-permission android:name="android.permission.FOREGROUND_SERVICE_DATA_SYNC" />
 *
 *   // ... et DANS <application>, à côté de .CamService :
 *   <service
 *       android:name=".BleRelay"
 *       android:exported="false"
 *       android:foregroundServiceType="dataSync" />
 *
 *   // AUCUNE dépendance Gradle (API framework uniquement), contrairement à
 *   // UsbRelay.kt (usb-serial-for-android).
 *
 *   // Démarrage (MainActivity inchangée) — les permissions BLUETOOTH_SCAN /
 *   // BLUETOOTH_CONNECT sont runtime sur API 31+ ( ACCESS_FINE_LOCATION sous
 *   // API 31 ) ; à demander dans l'UI avant le 1er démarrage :
 *   if (Build.VERSION.SDK_INT >= 31 && (
 *       checkSelfPermission(android.Manifest.permission.BLUETOOTH_SCAN)
 *           != android.content.pm.PackageManager.PERMISSION_GRANTED ||
 *       checkSelfPermission(android.Manifest.permission.BLUETOOTH_CONNECT)
 *           != android.content.pm.PackageManager.PERMISSION_GRANTED)) {
 *       requestPermissions(arrayOf(
 *           android.Manifest.permission.BLUETOOTH_SCAN,
 *           android.Manifest.permission.BLUETOOTH_CONNECT), 7)
 *   }
 *   BleRelay.demarrer(this)     // startForegroundService
 *   BleRelay.arreter(this)      // stopService
 *   ou en debug :
 *   adb shell am start-foreground-service -n com.astrarover.app/.BleRelay
 * ---------------------------------------------------------------------------
 */

import android.Manifest
import android.annotation.SuppressLint
import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.app.Service
import android.bluetooth.BluetoothAdapter
import android.bluetooth.BluetoothDevice
import android.bluetooth.BluetoothGatt
import android.bluetooth.BluetoothGattCallback
import android.bluetooth.BluetoothGattCharacteristic
import android.bluetooth.BluetoothGattDescriptor
import android.bluetooth.BluetoothManager
import android.bluetooth.BluetoothProfile
import android.bluetooth.BluetoothStatusCodes
import android.content.Context
import android.content.Intent
import android.content.pm.PackageManager
import android.content.pm.ServiceInfo
import android.os.Build
import android.os.IBinder
import android.os.PowerManager
import android.os.SystemClock
import android.util.Log
import java.io.InputStream
import java.io.OutputStream
import java.net.InetSocketAddress
import java.net.ServerSocket
import java.net.Socket
import java.net.SocketTimeoutException
import java.util.UUID
import java.util.concurrent.CopyOnWriteArrayList
import java.util.concurrent.LinkedBlockingQueue
import java.util.concurrent.TimeUnit
import kotlin.concurrent.thread

// Permissions BLUETOOTH_SCAN/CONNECT demandees au runtime par MainActivity au demarrage ;
// le service ne demarre que si elles sont accordees -> MissingPermission est couvert.
@SuppressLint("MissingPermission")
class BleRelay : Service() {

    companion object {
        private const val TAG = "BleRelay"

        /** port d'écoute TCP (le relais PC vise <ip-tailscale-du-tel>:19091).
         *  19090 = UsbRelay (câble) ; 19091 = ce service (BLE). */
        const val PORT_TCP = 19091

        /** Nordic UART Service du firmware (ble.c / ble_nus.gatt) */
        private val UUID_NUS: UUID = UUID.fromString("6E400001-B5A3-F393-E0A9-E50E24DCCA9E")
        private val UUID_NUS_RX: UUID = UUID.fromString("6E400002-B5A3-F393-E0A9-E50E24DCCA9E")
        private val UUID_NUS_TX: UUID = UUID.fromString("6E400003-B5A3-F393-E0A9-E50E24DCCA9E")
        private val UUID_CCCD: UUID = UUID.fromString("00002902-0000-1000-8000-00805f9b34fb")
        private const val NOM_ROVER = "AstraRover"

        /** MTU négocié : 247 (header ATT de 3 o -> tranches de 244 o utiles) */
        private const val MTU_CIBLE = 247

        private const val ACTION_DEMARRER = "com.astrarover.app.BLE_RELAY_START"
        private const val ACTION_ARRETER = "com.astrarover.app.BLE_RELAY_STOP"

        private const val NOTIF_ID = 3          // 1 = CamService, 2 = UsbRelay
        private const val CHANNEL = "blerelay"

        /** au-delà, le client actif est considéré mort (le PC envoie @ping/3 s) */
        private const val TIMEOUT_CLIENT_MS = 20_000L

        /** garde-fou anti-emballement (le firmware a un rate-limit BLE de 20/s,
         *  mais on accepte les rafales locales et on protège le lien GATT) */
        private const val MAX_LIGNES_PAR_S = 200

        /** scan BLE : 5 s par tentative max */
        private const val SCAN_TIMEOUT_MS = 5_000L

        /** watchdog : sonde `ping` après 5 s de silence, abandon après 5 s */
        private const val WATCHDOG_SILENCE_MS = 5_000L
        private const val WATCHDOG_PONG_MS = 5_000L

        /** reconnexion : backoff 1 s -> double -> 15 s max */
        private const val BACKOFF_MS_DEBUT = 1_000L
        private const val BACKOFF_MS_MAX = 15_000L

        /** SharedPreferences du token (mêmes clés que MainActivity) */
        private const val PREFS = "rover"
        private const val PREF_TOKEN = "token"
        private const val TOKEN_DEFAUT = "ASTRA-CHANGE-ME-7f3d9a2c"

        // --- état visible depuis l'UI / logcat (pas besoin de binder)
        @Volatile var instance: BleRelay? = null; private set
        @Volatile var gattConnecte: Boolean = false; private set
        @Volatile var authentifie: Boolean = false; private set
        @Volatile var mtuNegocie: Int = 0; private set
        @Volatile var dernierErreur: String? = null; private set
        @Volatile var clientsConnectes: Int = 0; private set
        @Volatile var lignesVersBle: Long = 0; private set
        @Volatile var lignesDepuisBle: Long = 0; private set

        fun demarrer(ctx: Context) {
            val i = Intent(ctx, BleRelay::class.java).setAction(ACTION_DEMARRER)
            try {
                if (Build.VERSION.SDK_INT >= 26) ctx.startForegroundService(i)
                else ctx.startService(i)
            } catch (e: Exception) {
                Log.e(TAG, "démarrage refusé : ${e.message}")
            }
        }

        fun arreter(ctx: Context) {
            try {
                ctx.startService(Intent(ctx, BleRelay::class.java).setAction(ACTION_ARRETER))
            } catch (e: Exception) {
                try { ctx.stopService(Intent(ctx, BleRelay::class.java)) } catch (_: Exception) {}
            }
        }
    }

    // ------------------------------------------------------------------ état
    @Volatile private var actif = false
    @Volatile private var gatt: BluetoothGatt? = null
    @Volatile private var charRx: BluetoothGattCharacteristic? = null
    @Volatile private var charTx: BluetoothGattCharacteristic? = null
    @Volatile private var ecrivain: ClientTcp? = null

    private val clients = CopyOnWriteArrayList<ClientTcp>()
    private val verrouBle = Any()         // sérialise la file d'écriture GATT
    private val verrouRole = Any()         // attribue le rôle « actif » sans course

    /** file de tranches à écrire sur RX ; `debut` marque la 1re tranche d'une ligne */
    private class Tranche(val octets: ByteArray, val debut: Boolean)

    private val fileEcriture = ArrayDeque<Tranche>()
    @Volatile private var ecritureEnVol = false

    @Volatile private var derniereNotif = 0L
    @Volatile private var attentePong = false
    @Volatile private var tPong = 0L
    @Volatile private var backoffMs = 0L

    private var serveur: ServerSocket? = null
    private var filBle: Thread? = null
    private var filTcp: Thread? = null
    private var filChien: Thread? = null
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

        fun demarrerEcriture() {
            thread(isDaemon = true, name = "blerelay-w$num") {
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
        // même stratégie que CamService/UsbRelay : process vivant en arrière-plan
        val nm = getSystemService(NotificationManager::class.java)
        nm.createNotificationChannel(
            NotificationChannel(CHANNEL, "AstraRover lien BLE", NotificationManager.IMPORTANCE_LOW)
        )
        val notif = construireNotification("en attente du rover (BLE)")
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
        actif = true
        filBle = thread(isDaemon = true, name = "blerelay-ble") { boucleBle() }
        filTcp = thread(isDaemon = true, name = "blerelay-tcp") { boucleTcp() }
        filChien = thread(isDaemon = true, name = "blerelay-watchdog") { boucleChienDeGarde() }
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
        libererVeille()
        instance = null
        super.onDestroy()
    }

    private fun nettoyer() {
        actif = false
        ecrireLigne("stop", prioritaire = true)    // dernière sécurité avant de couper
        try { serveur?.close() } catch (_: Exception) {}
        serveur = null
        for (c in clients) c.fermer()
        clients.clear()
        ecrivain = null
        clientsConnectes = 0
        fermerGatt()
        filBle?.interrupt()
        filTcp?.interrupt()
        filChien?.interrupt()
    }

    // ------------------------------------------------------------ permissions
    private fun permissionsBleAccordees(): Boolean {
        val pk = PackageManager.PERMISSION_GRANTED
        return if (Build.VERSION.SDK_INT >= 31) {
            checkSelfPermission(Manifest.permission.BLUETOOTH_SCAN) == pk &&
                checkSelfPermission(Manifest.permission.BLUETOOTH_CONNECT) == pk
        } else {
            checkSelfPermission(Manifest.permission.ACCESS_FINE_LOCATION) == pk
        }
    }

    // ---------------------------------------------------------------- BLE (NUS)
    /** Boucle de reconnexion : scan « AstraRover » -> GATT (backoff 1 s -> 15 s). */
    private fun boucleBle() {
        while (actif) {
            if (gatt == null) {
                if (!permissionsBleAccordees()) {
                    dernierErreur = "permission BLE manquante (à accorder dans l'UI)"
                    try { Thread.sleep(2_000) } catch (_: InterruptedException) { return }
                    continue
                }
                if (backoffMs > 0) {
                    Log.i(TAG, "reconnexion BLE dans ${backoffMs / 1000.0} s")
                    try { Thread.sleep(backoffMs) } catch (_: InterruptedException) { return }
                    backoffMs = minOf(backoffMs * 2, BACKOFF_MS_MAX)
                }
                val adapter = adaptateurBle()
                if (adapter == null) {
                    dernierErreur = "Bluetooth indisponible (désactivé ou absent)"
                    backoffMs = maxOf(backoffMs, BACKOFF_MS_DEBUT)
                    continue
                }
                val peripherique = chercherRover(adapter, SCAN_TIMEOUT_MS)
                if (peripherique == null) {
                    dernierErreur = "rover « $NOM_ROVER » introuvable (portée ~10 m ?)"
                    backoffMs = maxOf(backoffMs, BACKOFF_MS_DEBUT)
                    continue
                }
                Log.i(TAG, "rover trouvé ${peripherique.address} -> connexion GATT")
                try {
                    gatt = peripherique.connectGatt(
                        this, false, rappelGatt, BluetoothDevice.TRANSPORT_LE)
                    if (gatt == null) {
                        dernierErreur = "connectGatt a rendu null"
                        backoffMs = maxOf(backoffMs, BACKOFF_MS_DEBUT)
                    }
                } catch (e: Exception) {
                    dernierErreur = "connexion GATT impossible : ${e.message}"
                    Log.e(TAG, "connexion GATT", e)
                    backoffMs = maxOf(backoffMs, BACKOFF_MS_DEBUT)
                }
            }
            try { Thread.sleep(300) } catch (_: InterruptedException) { return }
        }
    }

    private fun adaptateurBle(): BluetoothAdapter? = try {
        (getSystemService(Context.BLUETOOTH_SERVICE) as? BluetoothManager)?.adapter
            ?.takeIf { it.isEnabled }
    } catch (e: Exception) {
        Log.e(TAG, "adaptateur BLE : ${e.message}")
        null
    }

    /** Scan bloquant avec filtre sur le nom annoncé (l'adv ne porte que flags + nom). */
    private fun chercherRover(adapter: BluetoothAdapter, timeoutMs: Long): BluetoothDevice? {
        val scanner = try { adapter.bluetoothLeScanner } catch (e: Exception) {
            Log.e(TAG, "scanner indisponible : ${e.message}"); null
        } ?: return null
        var trouve: BluetoothDevice? = null
        val cb = object : android.bluetooth.le.ScanCallback() {
            override fun onScanResult(callbackType: Int, result: android.bluetooth.le.ScanResult) {
                val d = result.device ?: return
                val nom = d.name ?: result.scanRecord?.deviceName ?: ""
                Log.i(TAG, "adv vu: nom='$nom' rssi=${result.rssi} addr=${d.address}")
                if (nom.contains(NOM_ROVER)) trouve = d
            }
            override fun onScanFailed(errorCode: Int) {
                dernierErreur = "scan BLE échoué (code $errorCode)"
                Log.e(TAG, "scan échoué : $errorCode")
            }
        }
        try {
            // PAS de ScanFilter sur le nom : sur beaucoup de tels le nom est dans le
            // scan-response et le filtre materiel le rate -> on scanne tout, on filtre
            // dans le callback (nom.contains(NOM_ROVER)).
            val reglages = android.bluetooth.le.ScanSettings.Builder()
                .setScanMode(android.bluetooth.le.ScanSettings.SCAN_MODE_LOW_LATENCY)
                .build()
            scanner.startScan(null, reglages, cb)
        } catch (e: Exception) {
            dernierErreur = "démarrage du scan impossible : ${e.message}"
            return null
        }
        val fin = SystemClock.elapsedRealtime() + timeoutMs
        while (trouve == null && actif && SystemClock.elapsedRealtime() < fin)
            try { Thread.sleep(50) } catch (_: InterruptedException) { break }
        try { scanner.stopScan(cb) } catch (_: Exception) {}
        return trouve
    }

    /** Rappel GATT : connexion -> MTU 247 -> services -> notify TX -> auth. */
    private val rappelGatt = object : BluetoothGattCallback() {

        override fun onConnectionStateChange(g: BluetoothGatt, status: Int, newState: Int) {
            when (newState) {
                BluetoothProfile.STATE_CONNECTED -> {
                    Log.i(TAG, "GATT connecté (status=$status) -> requestMtu($MTU_CIBLE)")
                    // MTU 247 d'abord (48 -> 244 o utiles par write), services ensuite :
                    // onMtuChanged appelle discoverServices().
                    if (!g.requestMtu(MTU_CIBLE)) {
                        Log.w(TAG, "requestMtu refusé -> découverte directe (MTU 23)")
                        if (!g.discoverServices()) perteBle("discoverServices refusé")
                    }
                }
                BluetoothProfile.STATE_DISCONNECTED -> {
                    Log.w(TAG, "GATT déconnecté (status=$status)")
                    perteBle("déconnexion GATT (status=$status)")
                }
            }
        }

        override fun onMtuChanged(g: BluetoothGatt, mtu: Int, status: Int) {
            mtuNegocie = if (status == 0) mtu else 23
            Log.i(TAG, "MTU négocié : $mtuNegocie (status=$status) -> découverte des services")
            if (!g.discoverServices())
                perteBle("discoverServices refusé")
        }

        override fun onServicesDiscovered(g: BluetoothGatt, status: Int) {
            if (status != BluetoothGatt.GATT_SUCCESS) {
                perteBle("découverte des services échouée (status=$status)")
                return
            }
            val nus = g.getService(UUID_NUS)
            val rx = nus?.getCharacteristic(UUID_NUS_RX)
            val tx = nus?.getCharacteristic(UUID_NUS_TX)
            if (rx == null || tx == null || (rx.properties and
                    BluetoothGattCharacteristic.PROPERTY_WRITE) == 0) {
                perteBle("service NUS incomplet (RX/TX absents)")
                return
            }
            charRx = rx
            charTx = tx
            Log.i(TAG, "NUS trouvé -> activation des notifications TX")
            if (!g.setCharacteristicNotification(tx, true)) {
                perteBle("setCharacteristicNotification refusé")
                return
            }
            // CCCD 0x2902 = ENABLE_NOTIFICATION_VALUE (API 33+ : nouvelle signature)
            try {
                val ok = if (Build.VERSION.SDK_INT >= 33) {
                    // API 33+ : writeDescriptor renvoie un int, SUCCESS == 0 (PAS un bool)!
                    g.writeDescriptor(tx.getDescriptor(UUID_CCCD)!!,
                        BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE) == BluetoothStatusCodes.SUCCESS
                } else {
                    @Suppress("DEPRECATION")
                    tx.getDescriptor(UUID_CCCD)?.let {
                        it.value = BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE
                        @Suppress("DEPRECATION")
                        g.writeDescriptor(it)
                    } ?: false
                }
                if (!ok) perteBle("writeDescriptor CCCD refusé")
            } catch (e: Exception) {
                perteBle("CCCD impossible : ${e.message}")
            }
        }

        override fun onDescriptorWrite(g: BluetoothGatt, d: BluetoothGattDescriptor, status: Int) {
            if (status != BluetoothGatt.GATT_SUCCESS) {
                perteBle("CCCD refusé (status=$status)")
                return
            }
            Log.i(TAG, "notifications TX activées -> auth")
            gattConnecte = true
            derniereNotif = SystemClock.elapsedRealtime()
            // AUTH : le canal BLE du firmware exige `auth <token>` en 1re ligne.
            // Le token vient des SharedPreferences ; MASQUÉ dans logcat.
            val token = lireToken()
            ecrireLigne("auth $token")
        }

        override fun onCharacteristicWrite(g: BluetoothGatt, c: BluetoothGattCharacteristic,
                                            status: Int) {
            synchronized(verrouBle) { ecritureEnVol = false }
            if (status != BluetoothGatt.GATT_SUCCESS)
                Log.w(TAG, "write RX status=$status (on continue)")
            pomperEcritures()
        }

        @Suppress("DEPRECATION", "OVERRIDE_DEPRECATION")
        override fun onCharacteristicChanged(g: BluetoothGatt, c: BluetoothGattCharacteristic) {
            if (Build.VERSION.SDK_INT < 33) {
                @Suppress("DEPRECATION")
                val v = c.value ?: return
                recevoirOctets(v)
            }
        }

        override fun onCharacteristicChanged(g: BluetoothGatt, c: BluetoothGattCharacteristic,
                                             valeur: ByteArray) {
            recevoirOctets(valeur)
        }
    }

    private fun lireToken(): String = try {
        getSharedPreferences(PREFS, MODE_PRIVATE).getString(PREF_TOKEN, TOKEN_DEFAUT)
            ?: TOKEN_DEFAUT
    } catch (e: Exception) {
        Log.w(TAG, "token illisible : ${e.message}")
        TOKEN_DEFAUT
    }

    // ------------------------------------------------- octets TX -> lignes
    private val accumulateur = StringBuilder()

    /** Notifications TX du rover : découpe en lignes, diffuse aux clients TCP. */
    private fun recevoirOctets(octets: ByteArray) {
        derniereNotif = SystemClock.elapsedRealtime()
        synchronized(accumulateur) {
            for (i in octets.indices) {
                val c = octets[i].toInt() and 0xFF
                when {
                    c == 0x0A -> {                          // '\n'
                        val ligne = accumulateur.toString().trim()
                        accumulateur.setLength(0)
                        if (ligne.isNotEmpty()) traiterLigneRover(ligne)
                    }
                    c == 0x0D -> {}                          // '\r' ignoré
                    accumulateur.length < 1024 -> accumulateur.append(c.toChar())
                    else -> accumulateur.setLength(0)        // ligne aberrante jetée
                }
            }
        }
    }

    /** Ligne venue du rover : évente le watchdog, gère l'auth, diffuse aux clients. */
    private fun traiterLigneRover(ligne: String) {
        lignesDepuisBle++
        Log.i(TAG, "NUS -> $ligne")
        if (ligne == "pong") attentePong = false
        if (!authentifie && ligne.startsWith("ok auth")) {
            authentifie = true
            backoffMs = 0                     // reconnexion immédiate si perte future
            Log.i(TAG, "authentifié (mtu=$mtuNegocie) -> stop de sécurité")
            // SÉCURITÉ : à CHAQUE (re)connexion on repart d'un état arrêté AVANT
            // d'annoncer le lien comme utilisable (le `stop` du relais PC arrive
            // souvent pendant l'auth et est répondu `@err auth_pending`).
            ecrireLigne("stop", prioritaire = true)
            diffuserControle("@ble up")
            majNotification("rover BLE connecté (mtu=$mtuNegocie) — écoute $PORT_TCP")
        }
        if (ligne.startsWith("err auth")) {
            dernierErreur = "auth refusée par le rover (token ?) — reconnexion en boucle"
            // le firmware déconnecte après « err auth » (ble.c) : perteBle suivra
        }
        for (c in clients) c.envoyer(ligne)
    }

    // ------------------------------------------------- écritures vers RX NUS
    /** Taille utile d'une tranche : MTU - 3 (header ATT) ; 20 o si MTU inconnu. */
    private fun tailleTranche(): Int {
        val mtu = mtuNegocie
        return if (mtu in 23..517) mtu - 3 else 20
    }

    /**
     * Enfile une ligne vers le NUS (fragmentée en tranches de tailleTranche()).
     * prioritaire=true (`stop`) : saute les autres lignes EN ATTENTE, mais JAMAIS
     * au milieu d'une ligne en cours (sinon la concaténation des tranches donnerait
     * « move 30 0 0stop » côté rover) — le stop part dès que la ligne courante est
     * finie, avant toutes les autres.
     */
    private fun ecrireLigne(ligne: String, prioritaire: Boolean = false): Boolean {
        if (gatt == null || charRx == null) return false
        val octets = (ligne + "\n").toByteArray(Charsets.UTF_8)
        val taille = tailleTranche()
        val tranches = ArrayList<Tranche>((octets.size + taille - 1) / taille)
        var i = 0
        while (i < octets.size) {
            val fin = minOf(i + taille, octets.size)
            tranches.add(Tranche(octets.copyOfRange(i, fin), i == 0))
            i = fin
        }
        synchronized(verrouBle) {
            if (!prioritaire) {
                fileEcriture.addAll(tranches)
            } else {
                // 1re tranche qui OUVRIT une nouvelle ligne = point d'insertion sûr
                val idx = fileEcriture.indexOfFirst { it.debut }
                if (idx < 0) fileEcriture.addAll(tranches)
                else {
                    var p = idx
                    for (t in tranches) { fileEcriture.add(p, t); p++ }
                }
            }
        }
        lignesVersBle++
        // jamais de token dans logcat (le PC peut relayer `auth <token>`)
        Log.i(TAG, "BLE <- " + if (ligne.startsWith("auth", true)) "auth ***" else ligne)
        pomperEcritures()
        return true
    }

    /** (gatt, caractéristique RX, tranche) tirés de la file sous verrou. */
    private class EcritureEnVol(val g: BluetoothGatt,
                                val char: BluetoothGattCharacteristic,
                                val tranche: Tranche)

    private fun prendreProchaineEcriture(): EcritureEnVol? {
        synchronized(verrouBle) {
            if (ecritureEnVol) return null
            val g = gatt ?: return null
            val char = charRx ?: return null
            val t = fileEcriture.removeFirstOrNull() ?: return null
            ecritureEnVol = true
            return EcritureEnVol(g, char, t)
        }
    }

    /** Écrit la tranche suivante sur RX ; une seule écriture GATT à la fois. */
    private fun pomperEcritures() {
        val e = prendreProchaineEcriture() ?: return
        val ok = try {
            if (Build.VERSION.SDK_INT >= 33)
                // API 33+ : writeCharacteristic renvoie un int, SUCCESS == 0 (PAS un bool)!
                e.g.writeCharacteristic(e.char, e.tranche.octets,
                    BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT) == BluetoothStatusCodes.SUCCESS
            else {
                @Suppress("DEPRECATION")
                e.char.value = e.tranche.octets
                @Suppress("DEPRECATION")
                e.char.writeType = BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT
                @Suppress("DEPRECATION")
                e.g.writeCharacteristic(e.char)
            }
        } catch (ex: Exception) {
            Log.e(TAG, "writeCharacteristic : ${ex.message}")
            false
        }
        if (!ok) {
            synchronized(verrouBle) { ecritureEnVol = false }
            perteBle("écriture impossible sur RX")
        }
    }

    private fun perteBle(raison: String) {
        val g = gatt
        if (g == null) return
        dernierErreur = "BLE perdu : $raison"
        Log.w(TAG, "BLE perdu : $raison")
        fermerGatt()
        attentePong = false
        backoffMs = maxOf(backoffMs, BACKOFF_MS_DEBUT)
        // NB : pas de `stop` possible (lien mort) — le firmware coupe LUI-MÊME les
        // moteurs à la déconnexion BLE s'il ne reste aucun autre client (ble.c).
        diffuserControle("@ble down")
        majNotification("rover BLE perdu — reconnexion automatique")
    }

    private fun fermerGatt() {
        val ancien: BluetoothGatt? = synchronized(verrouBle) {
            val g = gatt
            gatt = null
            g
        }
        charRx = null
        charTx = null
        gattConnecte = false
        authentifie = false
        mtuNegocie = 0
        synchronized(verrouBle) {
            fileEcriture.clear()
            ecritureEnVol = false
        }
        synchronized(accumulateur) { accumulateur.setLength(0) }
        try { ancien?.disconnect() } catch (_: Exception) {}
        try { ancien?.close() } catch (_: Exception) {}
    }

    // ---------------------------------------------------------- chien de garde
    /** Sonde `ping` après silence ; lien cassé si aucun `pong` (-> reconnexion). */
    private fun boucleChienDeGarde() {
        while (actif) {
            try { Thread.sleep(500) } catch (_: InterruptedException) { return }
            if (!actif || gatt == null || !authentifie) continue
            val now = SystemClock.elapsedRealtime()
            if (attentePong) {
                if (now - tPong > WATCHDOG_PONG_MS) {
                    Log.w(TAG, "watchdog : aucun pong -> lien BLE cassé")
                    try { gatt?.disconnect() } catch (_: Exception) {}
                    // perteBle suivra via onConnectionStateChange (DISCONNECTED)
                }
            } else if (now - derniereNotif > WATCHDOG_SILENCE_MS) {
                attentePong = true
                tPong = now
                ecrireLigne("ping")
            }
        }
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
            thread(isDaemon = true, name = "blerelay-r$numero") { servir(c) }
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
        val pret = gattConnecte && authentifie
        c.envoyer("@ready proto=1 ble=${if (pret) "up" else "none"}")
        if (!c.roleActif) c.envoyer("@readonly")
        majNotification("${clients.size} client(s) — ${if (pret) "BLE ok" else "BLE absent"}")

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
        if (etaitActif && gatt != null) {
            // SÉCURITÉ : plus personne ne pilote -> consigne 0 sur le NUS
            ecrireLigne("stop", prioritaire = true)
            Log.i(TAG, "client actif parti -> stop envoyé au NUS")
        }
        majNotification("${clients.size} client(s) — ${if (gattConnecte) "BLE ok" else "BLE absent"}")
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
                        // force une reconnexion complète (scan -> GATT -> auth -> stop)
                        diffuserControle("@ble down")
                        perteBle("@reset demandé")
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
        if (gatt == null) {
            c.envoyer("@err ble_down")
            return
        }
        // auth en cours : seules les lignes d'auth passent (le `stop` du relais PC
        // reçu ici est répondu auth_pending ; le téléphone envoie lui-même un
        // stop de sécurité dès que « ok auth » arrive).
        if (!authentifie && !ligne.startsWith("auth", true)) {
            c.envoyer("@err auth_pending")
            return
        }
        c.lignes++
        val prioritaire = ligne.substringBefore(' ').lowercase() == "stop"
        if (!ecrireLigne(ligne, prioritaire)) c.envoyer("@err ble_down")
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

    private fun diffuserControle(ligne: String) {
        for (c in clients) c.envoyer(ligne)
    }

    // ---------------------------------------------------------- confort
    private fun demanderVeille() {
        try {
            val pm = getSystemService(Context.POWER_SERVICE) as PowerManager
            val w = pm.newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "AstraRover:BleRelay")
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
        return b.setContentTitle("AstraRover — lien BLE")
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
