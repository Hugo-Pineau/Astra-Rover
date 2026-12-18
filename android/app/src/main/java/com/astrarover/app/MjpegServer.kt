package com.astrarover.app

import android.graphics.ImageFormat
import android.graphics.Rect
import android.graphics.SurfaceTexture
import android.graphics.YuvImage
import android.hardware.Camera
import android.util.Log
import java.io.ByteArrayOutputStream
import java.io.OutputStream
import java.net.InetSocketAddress
import java.net.ServerSocket
import java.net.Socket
import java.util.concurrent.ConcurrentLinkedQueue
import java.util.concurrent.atomic.AtomicBoolean
import kotlin.concurrent.thread

/**
 * Serveur MJPEG minimal : la caméra arrière du téléphone est servie en
 * http://<IP-tel>:8081/video  (multipart/x-mixed-replace) pour le PC.
 *
 * Correctifs anti "frames vertes/violettes" (voir revue de code) :
 *  1. UN SEUL producteur : toutes les opérations caméra passent par `camLock`;
 *     openCameraLocked() ferme ET join l'ancien encodeur avant d'en créer un nouveau
 *     (avant: watchdog + restart URL + attachSurface pouvaient lancer 2 Camera/2 encodeurs
 *     qui se partageaient `latestNv21` -> buffer d'une résolution encodé avec les dims
 *     d'une autre -> offset chroma faux -> JPEG vert/violet).
 *  2. Chaque frame NV21 est taguée avec SES dimensions (Nv21Frame) : l'encodeur n'utilise
 *     jamais des dims capturées d'une autre génération de caméra.
 *  3. Validation stricte avant encodage : buffer == w*h*3/2 exactement + SOI/EOI du JPEG,
 *     sinon la frame est DROPPÉE (jamais envoyée au PC).
 *  4. Pool de buffers NV21 : le callback emprunte un buffer libre, l'encodeur le rend
 *     APRÈS encodage -> la caméra n'écrit jamais dans un buffer en cours de lecture.
 *  5. Push : en-tête HTTP multipart + Content-Length par frame (avant: pas d'en-tête,
 *     pas de Content-Length -> client PC qui parse de travers = frames tronquées).
 *  6. Restart caméra sérialisé et watchdog à 5 s (avant: 3 s -> churn de restarts).
 */
class MjpegServer(private val port: Int = 8081) {

    companion object {
        private const val TAG = "MjpegServer"
        private const val BOUNDARY = "frame"
        private const val MAX_POOL = 4          // buffers NV21 en circulation
        private const val MIN_W = 160; private const val MAX_W = 1280
        private const val MIN_H = 120; private const val MAX_H = 720
        private const val WATCHDOG_MS = 5000L   // restart caméra si 0 frame pendant ce délai
    }

    @Volatile var running = false; private set
    @Volatile var frameCount = 0L          // nb de frames produites depuis le dernier start (UI + logcat)
    @Volatile var seq = 0L; private set    // n° de frame courante : on n'envoie QUE les frames neuves
    @Volatile var droppedFrames = 0L        // frames invalides/partialelles JAMAIS encodées (diagnostic)

    // qualité réglable à chaud via l'URL : /video?w=640&h=480&q=75&fps=20
    @Volatile var jpegQ = 55
    @Volatile var targetW = 320
    @Volatile var targetH = 240
    @Volatile var serveFps = 30

    /** cible push "host:port" : le téléphone POUSSE le flux MJPEG vers le PC */
    @Volatile var pushTarget: String? = null
    @Volatile var lastPushOk = false
    @Volatile var lastPushError: String? = null
    @Volatile var pushFramesSent = 0L
    private var pushThread: Thread? = null

    // ---- état caméra, TOUJOURS manipulé sous camLock (producteur unique garanti) ----
    private val camLock = Object()
    private var server: ServerSocket? = null
    private var cam: Camera? = null
    private var pw = 0
    private var ph = 0
    private var currentSurface: SurfaceTexture? = null
    private var onFrameCb: (ByteArray) -> Unit = {}
    private var encoderThread: Thread? = null
    private var encoderAlive: AtomicBoolean? = null

    // frame NV21 taguée avec SES propres dimensions (anti mismatch dims/buffer)
    private class Nv21Frame(val data: ByteArray, val w: Int, val h: Int)
    private val encLock = Object()
    private var latestNv21: Nv21Frame? = null

    // pool de buffers : le callback caméra emprunte, l'encodeur rend après encodage
    private val bufferPool = ConcurrentLinkedQueue<ByteArray>()
    private var poolBufSize = 0

    // dernière frame JPEG complète publiée (tableau immutable) avec son n° de séquence
    private class JpegFrame(val jpeg: ByteArray, val seq: Long, val w: Int, val h: Int)
    private val frameLock = Object()
    private var latestJpeg: JpegFrame? = null

    // ----------------------------------------------------------------------------- start/stop

    fun start(surfaceTexture: SurfaceTexture? = null, onFrame: (ByteArray) -> Unit = {}) {
        synchronized(camLock) {
            if (running) return                       // idempotent : jamais 2 démarrages concurrents
            running = true
            currentSurface = surfaceTexture
            onFrameCb = onFrame
            frameCount = 0L; seq = 0L; droppedFrames = 0L
            synchronized(frameLock) { latestJpeg = null }
            openCameraLocked()                        // producteur unique, sous le lock
        }
        // watchdog : 0 frame pendant WATCHDOG_MS -> restart caméra (sérialisé via camLock)
        thread(isDaemon = true) {
            var last = frameCount
            var lastChange = System.currentTimeMillis()
            while (running) {
                Thread.sleep(1000)
                val fc = frameCount
                if (fc != last) { last = fc; lastChange = System.currentTimeMillis() }
                else if (System.currentTimeMillis() - lastChange > WATCHDOG_MS) {
                    Log.e(TAG, "WATCHDOG: 0 frame depuis ${WATCHDOG_MS} ms (frameCount=$fc) -> restart caméra")
                    lastChange = System.currentTimeMillis()
                    synchronized(camLock) {
                        if (running && frameCount == last) {
                            try { openCameraLocked() } catch (e: Exception) { Log.e(TAG, "watchdog restart: ${e.message}") }
                        }
                    }
                }
            }
        }
        // ServerSocket dans un thread dédié (JAMAIS sur le thread UI : NetworkOnMainThreadException)
        thread(isDaemon = true) {
            try {
                synchronized(camLock) { server = ServerSocket(port) }
                Log.i(TAG, "ServerSocket :$port ouvert")
            } catch (e: Exception) {
                Log.e(TAG, "ServerSocket :$port: ${e.message}")
                running = false
                return@thread
            }
            while (running) {
                try {
                    val srv = synchronized(camLock) { server } ?: break
                    val client = srv.accept()
                    thread(isDaemon = true) { serve(client) }
                } catch (_: Exception) { break }
            }
        }
    }

    fun stop() {
        pushThread?.interrupt(); pushThread = null; pushTarget = null
        lastPushOk = false; lastPushError = null; pushFramesSent = 0L
        synchronized(camLock) {
            running = false
            try { server?.close() } catch (_: Exception) {}
            server = null
            closeCameraLocked()
            currentSurface = null
            synchronized(frameLock) { latestJpeg = null }
        }
    }

    // ------------------------------------------------------------------- caméra (sous camLock)

    /** Ouvre (ou ré-ouvre) la caméra. DOIT être appelé sous camLock. Producteur unique garanti. */
    private fun openCameraLocked() {
        closeCameraLocked()   // ferme l'ancienne caméra + JOIN l'ancien encodeur (plus de thread fantôme)

        val c = try {
            Camera.open(Camera.CameraInfo.CAMERA_FACING_BACK)
        } catch (e: Exception) {
            Log.e(TAG, "Camera.open: ${e.message}")
            return
        }
        cam = c
        try {
            val p = c.parameters
            p.setPreviewFormat(ImageFormat.NV21)
            // résolution demandée, clampée puis snappée sur une taille supportée
            val tw = targetW.coerceIn(MIN_W, MAX_W)
            val th = targetH.coerceIn(MIN_H, MAX_H)
            val best = p.supportedPreviewSizes.minByOrNull { kotlin.math.abs(it.width - tw) + kotlin.math.abs(it.height - th) }
            if (best != null) p.setPreviewSize(best.width, best.height)
            try {
                val ranges = p.supportedPreviewFpsRange
                if (!ranges.isNullOrEmpty()) {
                    val r = ranges.minByOrNull { kotlin.math.abs(it[0] - 20000) + kotlin.math.abs(it[1] - 30000) }
                    if (r != null) p.setPreviewFpsRange(r[0], r[1])
                }
            } catch (_: Exception) {}
            try {
                // PAS d'autofocus : focus FIXE (scène rover = lointain ; l'AF continu
                // "pompe" et floute en roulant). FIXED, sinon INFINITY, sinon on
                // laisse le défaut constructeur — jamais de mode CONTINUOUS_*.
                val modes = p.supportedFocusModes ?: emptyList()
                when {
                    Camera.Parameters.FOCUS_MODE_FIXED in modes -> p.focusMode = Camera.Parameters.FOCUS_MODE_FIXED
                    Camera.Parameters.FOCUS_MODE_INFINITY in modes -> p.focusMode = Camera.Parameters.FOCUS_MODE_INFINITY
                }
                Log.i(TAG, "focusMode=${p.focusMode} (fixe, auto-focus desactive)")
            } catch (e: Exception) { Log.e(TAG, "focus: ${e.message}") }
            try {
                // stabilisateur vidéo (EIS capteur) : crop + compensation des tremblements
                if (p.isVideoStabilizationSupported) {
                    p.videoStabilization = true
                    Log.i(TAG, "videoStabilization ON")
                } else {
                    Log.i(TAG, "videoStabilization non supporte par ce capteur")
                }
            } catch (e: Exception) { Log.e(TAG, "stab: ${e.message}") }
            c.parameters = p
            c.setDisplayOrientation(90)

            // dims RÉELLES appliquées (relecture après setParameters)
            val ps = c.parameters.previewSize
            val w = ps.width; val h = ps.height
            pw = w; ph = h
            val bufSize = w * h * 3 / 2   // NV21 = Y (w*h) + chroma (w*h/2)
            poolBufSize = bufSize
            bufferPool.clear()
            repeat(MAX_POOL) { bufferPool.offer(ByteArray(bufSize)) }

            // génération : permet d'invalider proprement callbacks + encodeur à la fermeture
            val gen = AtomicBoolean(true)
            encoderAlive = gen

            // Callback AVEC buffer : on dépose la frame TAGUÉE (data + dims de CETTE caméra) puis on
            // réarme avec un buffer du pool -> la caméra n'écrase jamais un buffer en cours d'encodage.
            c.setPreviewCallbackWithBuffer { data, _ ->
                if (!gen.get() || data == null) return@setPreviewCallbackWithBuffer
                synchronized(encLock) {
                    latestNv21 = Nv21Frame(data, w, h)   // keep-only-latest + dims embarquées
                    encLock.notifyAll()
                }
                try {
                    val buf = bufferPool.poll() ?: ByteArray(bufSize)
                    c.addCallbackBuffer(buf)
                } catch (_: Exception) {}
            }

            // Surface de preview : TextureView réelle si fournie, sinon bidon (sinon 0 frame).
            try {
                val st = currentSurface
                c.setPreviewTexture(st ?: SurfaceTexture(0))
            } catch (e: Exception) {
                Log.e(TAG, "setPreviewTexture: ${e.message}")
            }
            try {
                repeat(2) {
                    val buf = bufferPool.poll() ?: ByteArray(bufSize)
                    c.addCallbackBuffer(buf)
                }
            } catch (_: Exception) {}
            c.startPreview()
            Log.i(TAG, "startPreview OK ${w}x${h} surface=${currentSurface != null}")

            // UN SEUL thread d'encodage par génération de caméra
            encoderThread = thread(isDaemon = true) {
                val out = ByteArrayOutputStream()
                while (gen.get()) {
                    val f = synchronized(encLock) {
                        while (gen.get() && latestNv21 == null) {
                            try { encLock.wait(500) } catch (_: InterruptedException) {}
                        }
                        val t = latestNv21; latestNv21 = null; t
                    } ?: continue
                    try {
                        // VALIDATION : buffer NV21 exact (sinon frame partielle ou mixée -> drop)
                        if (f.data.size != f.w * f.h * 3 / 2) {
                            droppedFrames++
                            if (droppedFrames % 20 == 1L) Log.w(TAG, "frame droppee: taille=${f.data.size} attendu=${f.w * f.h * 3 / 2} (${f.w}x${f.h})")
                            continue
                        }
                        val yuv = YuvImage(f.data, ImageFormat.NV21, f.w, f.h, null)
                        out.reset()
                        val ok = yuv.compressToJpeg(Rect(0, 0, f.w, f.h), jpegQ.coerceIn(10, 90), out)
                        val jpeg = out.toByteArray()
                        // frame JPEG complète uniquement : SOI (FFD8) ... EOI (FFD9)
                        if (!ok || jpeg.size < 4 ||
                            jpeg[0] != 0xFF.toByte() || jpeg[1] != 0xD8.toByte() ||
                            jpeg[jpeg.size - 2] != 0xFF.toByte() || jpeg[jpeg.size - 1] != 0xD9.toByte()) {
                            droppedFrames++
                            Log.w(TAG, "JPEG invalide (ok=$ok taille=${jpeg.size}) -> frame droppee")
                            continue
                        }
                        onFrameCb(jpeg)
                        seq++
                        synchronized(frameLock) { latestJpeg = JpegFrame(jpeg, seq, f.w, f.h) }
                        frameCount++
                        if (frameCount % 30 == 0L) Log.i(TAG, "frames=$frameCount ${f.w}x${f.h} jpeg=${jpeg.size}B q=$jpegQ")
                    } catch (e: Exception) {
                        droppedFrames++
                        Log.e(TAG, "encode error: ${e.message}")
                    } finally {
                        // rend le buffer au pool APRES encodage (jamais pendant)
                        if (f.data.size == poolBufSize && bufferPool.size < MAX_POOL) bufferPool.offer(f.data)
                    }
                }
            }
        } catch (e: Exception) {
            Log.e(TAG, "openCamera: ${e.message}", e)
            try { c.release() } catch (_: Exception) {}
            cam = null
        }
    }

    /** Ferme la caméra et JOIN l'encodeur. DOIT être appelé sous camLock. */
    private fun closeCameraLocked() {
        val gen = encoderAlive; encoderAlive = null
        gen?.set(false)
        try { cam?.setPreviewCallbackWithBuffer(null) } catch (_: Exception) {}
        try { cam?.stopPreview() } catch (_: Exception) {}
        try { cam?.release() } catch (_: Exception) {}
        cam = null
        synchronized(encLock) { latestNv21 = null; encLock.notifyAll() }
        val t = encoderThread; encoderThread = null
        if (t != null) {
            try { t.interrupt() } catch (_: Exception) {}
            try { t.join(800) } catch (_: Exception) {}   // attend la mort du vieux producteur
        }
        bufferPool.clear()
    }

    /** La surface TextureView revient : ré-arme le preview (stop -> texture -> buffers -> start). */
    fun attachSurface(st: SurfaceTexture) {
        synchronized(camLock) {
            currentSurface = st
            if (!running) return
            val c = cam
            if (c == null) {
                try { openCameraLocked() } catch (e: Exception) { Log.e(TAG, "attachSurface openCamera: ${e.message}") }
                return
            }
            try {
                c.stopPreview()
                c.setPreviewTexture(st)
                val bs = pw * ph * 3 / 2
                bufferPool.clear()
                repeat(2) { c.addCallbackBuffer(bufferPool.poll() ?: ByteArray(bs)) }
                c.startPreview()
                Log.i(TAG, "attachSurface: preview ré-armé (${pw}x${ph})")
            } catch (e: Exception) {
                Log.e(TAG, "attachSurface: ${e.message}")
            }
        }
    }

    /** La surface TextureView est détruite : le preview va mourir (ré-armé par attachSurface). */
    fun onSurfaceLost() {
        synchronized(camLock) {
            try { cam?.stopPreview() } catch (_: Exception) {}
        }
        Log.i(TAG, "surface perdue: preview arrêté (sera ré-armé par attachSurface)")
    }

    // ----------------------------------------------------------------------------- push

    fun startPush() {
        val target = pushTarget ?: return
        val parts = target.split(":")
        val host = parts[0]
        val pport = parts.getOrNull(1)?.toIntOrNull() ?: 9090
        pushThread?.interrupt()
        pushThread = thread(isDaemon = true) {
            while (running && !Thread.currentThread().isInterrupted) {
                try {
                    val sock = Socket()
                    sock.connect(InetSocketAddress(host, pport), 5000)
                    sock.tcpNoDelay = true
                    lastPushOk = true; lastPushError = null; pushFramesSent = 0L
                    Log.i(TAG, "push CONNECTÉ à $host:$pport")
                    val out = sock.getOutputStream()
                    // EN-TÊTE HTTP multipart (indispensable au parseur PC) + boundary cohérent
                    out.write(httpHeader().toByteArray())
                    out.flush()
                    var lastSent = -1L
                    while (running && !sock.isClosed && !Thread.currentThread().isInterrupted) {
                        val f = synchronized(frameLock) { latestJpeg }
                        if (f != null && f.seq != lastSent) {
                            lastSent = f.seq
                            out.write(part(f.jpeg, f.seq).toByteArray(Charsets.US_ASCII) + f.jpeg + "\r\n".toByteArray(Charsets.US_ASCII))
                            out.flush()
                            pushFramesSent++
                            if (pushFramesSent % 30 == 0L) Log.i(TAG, "push $host:$pport: $pushFramesSent frames envoyées")
                        }
                        Thread.sleep(kotlin.math.max(8L, 1000L / serveFps.coerceAtLeast(1)))
                    }
                    try { sock.close() } catch (_: Exception) {}
                } catch (e: Exception) {
                    lastPushOk = false
                    lastPushError = e.message
                    Log.e(TAG, "push vers $host:$pport ÉCHOUÉ: ${e.message}")
                    try { Thread.sleep(2000) } catch (_: InterruptedException) { return@thread }
                }
            }
        }
    }

    // ----------------------------------------------------------------------------- pull (HTTP)

    private fun httpHeader(): String =
        "HTTP/1.0 200 OK\r\n" +
        "Content-Type: multipart/x-mixed-replace; boundary=$BOUNDARY\r\n" +
        "Access-Control-Allow-Origin: *\r\n" +
        "Cache-Control: no-store\r\n" +
        "X-Accel-Buffering: no\r\n" +
        "Connection: close\r\n\r\n"

    /** Une part multipart complète : boundary + Content-Type + Content-Length + JPEG. */
    private fun part(jpeg: ByteArray, s: Long): String =
        "--$BOUNDARY\r\nContent-Type: image/jpeg\r\nContent-Length: ${jpeg.size}\r\nX-Frame: $s\r\n\r\n"

    private fun serve(client: Socket) {
        try {
            client.tcpNoDelay = true   // désactive Nagle (sinon les petits write sont retardés)
            client.keepAlive = true
            val inp = client.getInputStream()
            val out: OutputStream = client.getOutputStream()
            client.soTimeout = 2000
            val req = try {
                val b = ByteArray(1024); val n = inp.read(b)
                if (n > 0) String(b, 0, n) else ""
            } catch (_: Exception) { "" }
            client.soTimeout = 0        // plus de timeout de lecture ensuite
            if (req.startsWith("OPTIONS")) {
                out.write(("HTTP/1.0 204 No Content\r\n" +
                        "Access-Control-Allow-Origin: *\r\n" +
                        "Access-Control-Allow-Methods: GET, OPTIONS\r\n" +
                        "Access-Control-Allow-Headers: *\r\n" +
                        "Access-Control-Allow-Private-Network: true\r\n\r\n").toByteArray())
                out.flush()
                client.close()
                return
            }
            // qualité demandée via l'URL : GET /video?w=640&h=480&q=75&fps=20 (clampée)
            Regex("[?&]w=(\\d+)").find(req)?.groupValues?.get(1)?.toIntOrNull()?.let { targetW = it.coerceIn(MIN_W, MAX_W) }
            Regex("[?&]h=(\\d+)").find(req)?.groupValues?.get(1)?.toIntOrNull()?.let { targetH = it.coerceIn(MIN_H, MAX_H) }
            Regex("[?&]q=(\\d+)").find(req)?.groupValues?.get(1)?.toIntOrNull()?.let { jpegQ = it.coerceIn(10, 80) }
            Regex("[?&]fps=(\\d+)").find(req)?.groupValues?.get(1)?.toIntOrNull()?.let { serveFps = it.coerceIn(5, 60) }
            // changement de résolution -> restart caméra UNE FOIS, sérialisé (pas un restart par client)
            if (running && (targetW != pw || targetH != ph)) {
                thread(isDaemon = true) {
                    synchronized(camLock) {
                        if (running && (targetW != pw || targetH != ph)) {
                            try {
                                Log.i(TAG, "résolution demandée ${targetW}x${targetH} q$jpegQ -> restart caméra")
                                openCameraLocked()
                            } catch (e: Exception) { Log.e(TAG, "applyResolution: ${e.message}") }
                        }
                    }
                }
            }
            out.write(httpHeader().toByteArray())
            var lastSent = -1L
            while (running && !client.isClosed) {
                val f = synchronized(frameLock) { latestJpeg }   // frame immutable et complète
                if (f != null && f.seq != lastSent) {
                    lastSent = f.seq
                    // une seule écriture par part : jamais de frame coupée/mélangée sur le flux
                    out.write(part(f.jpeg, f.seq).toByteArray(Charsets.US_ASCII))
                    out.write(f.jpeg)
                    out.write("\r\n".toByteArray(Charsets.US_ASCII))
                    out.flush()
                }
                Thread.sleep(kotlin.math.max(8L, 1000L / serveFps.coerceAtLeast(1)))
            }
        } catch (_: Exception) {
        } finally {
            try { client.close() } catch (_: Exception) {}
        }
    }
}
