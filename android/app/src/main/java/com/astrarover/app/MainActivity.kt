package com.astrarover.app

import android.Manifest
import android.content.pm.ActivityInfo
import android.content.pm.PackageManager
import android.os.Bundle
import android.view.MotionEvent
import android.graphics.SurfaceTexture
import android.view.TextureView
import android.view.View
import android.widget.Button
import android.widget.EditText
import android.widget.SeekBar
import android.widget.TextView
import android.widget.Toast
import androidx.appcompat.app.AppCompatActivity
import androidx.core.app.ActivityCompat
import kotlin.math.hypot

/**
 * AstraRover — appli téléphone = TÊTE du robot + télécommande + caméra push.
 * Onglet 1 (paysage) : visage seul. Onglet 2 (portrait) : 2 joysticks
 *   - gauche = déplacement (vx, vy), droite = pivot (w)
 */
class MainActivity : AppCompatActivity() {

    private lateinit var face: FaceView
    private lateinit var link: RoverLink
    private lateinit var mjpeg: MjpegServer
    private lateinit var ipEdit: EditText
    private lateinit var tokenEdit: EditText
    private lateinit var pushEdit: EditText
    private lateinit var statusTxt: TextView
    private lateinit var camTxt: TextView
    private lateinit var controlsPanel: View

    private var vx = 0; private var vy = 0; private var w = 0
    private var leftActive = false; private var rightActive = false
    private var controlsMode = false

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContentView(R.layout.activity_main)

        face = findViewById(R.id.face)
        controlsPanel = findViewById(R.id.controlsPanel)
        ipEdit = findViewById(R.id.ip)
        tokenEdit = findViewById(R.id.token)
        pushEdit = findViewById(R.id.push)
        statusTxt = findViewById(R.id.statusTxt)
        camTxt = findViewById(R.id.camTxt)

        val prefs = getSharedPreferences("rover", MODE_PRIVATE)
        ipEdit.setText(prefs.getString("ip", "10.194.178.52"))
        tokenEdit.setText(prefs.getString("token", "ASTRA-CHANGE-ME-7f3d9a2c"))
        pushEdit.setText(prefs.getString("push", "100.88.201.6:9090"))

        // onglets
        findViewById<Button>(R.id.tabFace).setOnClickListener { showFace() }
        findViewById<Button>(R.id.tabCtrl).setOnClickListener { showControls() }

        link = RoverLink { connected, status ->
            runOnUiThread {
                statusTxt.text = status
                if (!link.connected || face.state != FaceView.State.MOVING)
                    face.state = if (connected) FaceView.State.HAPPY else FaceView.State.ERROR
            }
        }

        findViewById<Button>(R.id.btnConnect).setOnClickListener {
            prefs.edit().putString("ip", ipEdit.text.toString()).putString("token", tokenEdit.text.toString()).apply()
            link.host = ipEdit.text.toString(); link.token = tokenEdit.text.toString()
            if (link.connected) link.disconnect() else link.connect()
        }
        findViewById<Button>(R.id.btnStop).setOnClickListener {
            leftActive = false; rightActive = false; vx = 0; vy = 0; w = 0
            link.stop()
        }
        findViewById<SeekBar>(R.id.speed).setOnSeekBarChangeListener(object : SeekBar.OnSeekBarChangeListener {
            override fun onProgressChanged(sb: SeekBar?, p: Int, fromUser: Boolean) {
                findViewById<TextView>(R.id.speedVal).text = "$p %"
                if (fromUser) link.speed(p.coerceIn(15, 40))
            }
            override fun onStartTrackingTouch(sb: SeekBar?) {}
            override fun onStopTrackingTouch(sb: SeekBar?) {}
        })
        findViewById<Button>(R.id.btnPush).setOnClickListener {
            val t = pushEdit.text.toString().trim()
            prefs.edit().putString("push", t).apply()
            mjpeg.pushTarget = t
            mjpeg.startPush()
            camTxt.text = "caméra push -> $t"
            Toast.makeText(this, "Push vers $t", Toast.LENGTH_SHORT).show()
        }

        // joystick gauche : translation (vx, vy)
        attachStick(findViewById(R.id.stickL), findViewById(R.id.knobL)) { dx, dy, active ->
            leftActive = active
            vx = dx; vy = dy
            face.lookX = vx / 100f; face.lookY = -vy / 100f
        }
        // joystick droit : pivot (w = horizontal)
        attachStick(findViewById(R.id.stickR), findViewById(R.id.knobR)) { dx, _, active ->
            rightActive = active
            w = dx
        }

        // envoi move à 20 Hz
        Thread {
            while (true) {
                if (link.connected && (leftActive || rightActive)) {
                    link.move(vx, vy, w)
                    if (face.state != FaceView.State.MOVING && link.connected) {
                        // l'état moving est géré ci-dessous
                    }
                }
                if (link.connected && (leftActive || rightActive)) face.state = FaceView.State.MOVING
                Thread.sleep(50)
            }
        }.start()

        // caméra : instance partagée avec le service foreground (CamService.mjpeg) pour survivre en arrière-plan
        mjpeg = CamService.mjpeg
        if (hasCamPerm()) CamService.ensureStarted(this)
        val camPreview = findViewById<TextureView>(R.id.camPreview)
        camPreview.surfaceTextureListener = object : TextureView.SurfaceTextureListener {
            override fun onSurfaceTextureAvailable(st: SurfaceTexture, w: Int, h: Int) {
                if (!hasCamPerm()) return
                if (!mjpeg.running) startCam(st)
                else mjpeg.attachSurface(st)   // surface recréée (changement d'onglet) : ré-arme le preview, sinon frameCount freeze
            }
            override fun onSurfaceTextureSizeChanged(st: SurfaceTexture, w: Int, h: Int) {}
            override fun onSurfaceTextureDestroyed(st: SurfaceTexture): Boolean {
                mjpeg.onSurfaceLost()
                return true
            }
            override fun onSurfaceTextureUpdated(st: SurfaceTexture) {}
        }
        if (hasCamPerm()) {
            startCam(camPreview.surfaceTexture)   // démarre tout de suite, sans attendre la surface
        } else {
            val perms = if (android.os.Build.VERSION.SDK_INT >= 33)
                arrayOf(Manifest.permission.CAMERA, Manifest.permission.RECORD_AUDIO, Manifest.permission.POST_NOTIFICATIONS)
            else
                arrayOf(Manifest.permission.CAMERA, Manifest.permission.RECORD_AUDIO)
            ActivityCompat.requestPermissions(this, perms, 1)
            camTxt.text = "caméra: permission CAMÉRA NON accordée — aucune frame (Réglages → Apps → AstraRover → Autorisations → Caméra)"
        }
        // statut caméra visible en continu (frameCount) — pour voir si des frames arrivent
        Thread {
            var lastFc = -1L
            while (true) {
                Thread.sleep(1000)
                runOnUiThread {
                    val fc = mjpeg.frameCount
                    val stall = if (mjpeg.running && lastFc >= 0 && fc == lastFc) " ⚠️ STALL" else ""
                    lastFc = fc
                    val push = mjpeg.pushTarget
                    val pushTxt = if (push != null)
                        " · push $push: " + (if (mjpeg.lastPushOk) "OK (${mjpeg.pushFramesSent} frames)" else "ÉCHEC: ${mjpeg.lastPushError ?: "connexion"}")
                    else ""
                    camTxt.text = if (mjpeg.running)
                        "caméra LIVE: $fc frames$stall · pull http://${localIp()}:8081/video$pushTxt"
                    else "caméra: arrêtée (running=false)$pushTxt"
                }
            }
        }.start()

        demanderPermsBle()
        findViewById<Button>(R.id.btnBle).setOnClickListener { lancerRelaisBle() }
        if (permsBleOk()) lancerRelaisBle()   // auto-start : lancer l'app suffit

        showFace()
    }

    // Permissions BLE runtime pour le relais PC -> tel -> BLE -> rover (BleRelay).
    private fun demanderPermsBle() {
        val perms = if (android.os.Build.VERSION.SDK_INT >= 31)
            arrayOf(Manifest.permission.BLUETOOTH_SCAN, Manifest.permission.BLUETOOTH_CONNECT)
        else
            arrayOf(Manifest.permission.ACCESS_FINE_LOCATION)   // scan BLE necessite la localisation <= API 30
        if (perms.any { ActivityCompat.checkSelfPermission(this, it) != PackageManager.PERMISSION_GRANTED })
            ActivityCompat.requestPermissions(this, perms, 2)
    }

    private fun permsBleOk() =
        if (android.os.Build.VERSION.SDK_INT >= 31)
            ActivityCompat.checkSelfPermission(this, Manifest.permission.BLUETOOTH_SCAN) == PackageManager.PERMISSION_GRANTED &&
            ActivityCompat.checkSelfPermission(this, Manifest.permission.BLUETOOTH_CONNECT) == PackageManager.PERMISSION_GRANTED
        else
            ActivityCompat.checkSelfPermission(this, Manifest.permission.ACCESS_FINE_LOCATION) == PackageManager.PERMISSION_GRANTED

    private fun lancerRelaisBle() {
        if (!permsBleOk()) { demanderPermsBle(); return }
        BleRelay.demarrer(this)   // startForegroundService, idempotent
        findViewById<Button>(R.id.btnBle).text = "🔗 RELAIS BLE LANCÉ (:19091)"
    }

    private fun hasCamPerm() =
        ActivityCompat.checkSelfPermission(this, Manifest.permission.CAMERA) == PackageManager.PERMISSION_GRANTED

    private fun startCam(st: SurfaceTexture?) {
        try {
            mjpeg.start(st)
            android.util.Log.i("MainActivity", "caméra démarrée, surface=${st != null}")
        } catch (e: Exception) {
            android.util.Log.e("MainActivity", "startCam: ${e.message}", e)
            runOnUiThread { camTxt.text = "caméra ERREUR: ${e.message}" }
        }
    }

    override fun onResume() {
        super.onResume()
        if (::mjpeg.isInitialized && hasCamPerm() && !mjpeg.running) startCam(null)
    }

    override fun onRequestPermissionsResult(requestCode: Int, permissions: Array<out String>, grantResults: IntArray) {
        super.onRequestPermissionsResult(requestCode, permissions, grantResults)
        if (requestCode == 1) {
            if (grantResults.isNotEmpty() && grantResults[0] == PackageManager.PERMISSION_GRANTED) {
                CamService.ensureStarted(this)   // service foreground -> caméra vivante même en arrière-plan
                val tv = findViewById<TextureView>(R.id.camPreview)
                if (!mjpeg.running) startCam(tv.surfaceTexture)
            } else {
                camTxt.text = "caméra: permission refusée — AUCUNE frame possible (voir Réglages → Apps → AstraRover → Autorisations)"
            }
        }
        if (requestCode == 2 && grantResults.all { it == PackageManager.PERMISSION_GRANTED }) {
            lancerRelaisBle()   // permissions BLE accordées -> relais BLE auto
        }
    }

    private fun showFace() {
        controlsMode = false
        controlsPanel.visibility = View.GONE
        face.visibility = View.VISIBLE
        requestedOrientation = ActivityInfo.SCREEN_ORIENTATION_LANDSCAPE
        findViewById<Button>(R.id.tabFace).setBackgroundColor(0xFF4ADE80.toInt())
        findViewById<Button>(R.id.tabCtrl).setBackgroundColor(0xFF1E2739.toInt())
    }

    private fun showControls() {
        controlsMode = true
        controlsPanel.visibility = View.VISIBLE
        face.visibility = View.GONE
        requestedOrientation = ActivityInfo.SCREEN_ORIENTATION_PORTRAIT
        findViewById<Button>(R.id.tabCtrl).setBackgroundColor(0xFF4ADE80.toInt())
        findViewById<Button>(R.id.tabFace).setBackgroundColor(0xFF1E2739.toInt())
    }

    /** joystick générique : onChange(dx, dy, active) avec dx,dy dans [-100,100] */
    private fun attachStick(stick: View, knob: View, onChange: (dx: Int, dy: Int, active: Boolean) -> Unit) {
        stick.setOnTouchListener { _, e ->
            val r = stick.width / 2f
            when (e.action) {
                MotionEvent.ACTION_DOWN, MotionEvent.ACTION_MOVE -> {
                    val dx = e.x - r; val dy = e.y - r
                    val d = hypot(dx.toDouble(), dy.toDouble()).toFloat()
                    val k = if (d > r) r / d else 1f
                    val nx = (dx * k / r * 100).toInt().coerceIn(-100, 100)
                    val ny = (-dy * k / r * 100).toInt().coerceIn(-100, 100)
                    knob.translationX = dx * k; knob.translationY = dy * k
                    onChange(nx, ny, d > 6 * resources.displayMetrics.density)
                }
                MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> {
                    knob.translationX = 0f; knob.translationY = 0f
                    onChange(0, 0, false)
                    if (link.connected) link.stop()
                }
            }
            true
        }
    }

    private fun localIp(): String {
        try {
            val en = java.net.NetworkInterface.getNetworkInterfaces()
            while (en.hasMoreElements()) {
                val ni = en.nextElement()
                val addr = ni.inetAddresses
                while (addr.hasMoreElements()) {
                    val a = addr.nextElement()
                    if (!a.isLoopbackAddress && a.hostAddress.contains(".")) return a.hostAddress
                }
            }
        } catch (_: Exception) {}
        return "?"
    }

    override fun onDestroy() {
        link.disconnect()
        // PAS de mjpeg.stop() ici : le service foreground CamService garde la caméra/serveur vivants en arrière-plan
        super.onDestroy()
    }
}
