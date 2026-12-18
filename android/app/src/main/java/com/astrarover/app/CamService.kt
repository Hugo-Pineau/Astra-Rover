package com.astrarover.app

import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.Service
import android.content.Context
import android.content.Intent
import android.content.pm.ServiceInfo
import android.os.Build
import android.os.IBinder

/**
 * Service foreground (type caméra) : maintient le process vivant quand l'app
 * passe en arrière-plan, donc le serveur MJPEG :8081 et la caméra continuent
 * de tourner -> plus de déconnexions récurrentes côté PC.
 */
class CamService : Service() {

    companion object {
        /** instance partagée : MainActivity et le service utilisent le MÊME serveur */
        val mjpeg = MjpegServer(8081)

        fun ensureStarted(ctx: Context) {
            val i = Intent(ctx, CamService::class.java)
            try {
                if (Build.VERSION.SDK_INT >= 26) ctx.startForegroundService(i) else ctx.startService(i)
            } catch (_: Exception) {
                try { ctx.startService(i) } catch (_: Exception) {}
            }
        }
    }

    override fun onBind(intent: Intent?): IBinder? = null

    override fun onCreate() {
        super.onCreate()
        val nm = getSystemService(NotificationManager::class.java)
        nm.createNotificationChannel(
            NotificationChannel("cam", "AstraRover caméra", NotificationManager.IMPORTANCE_LOW)
        )
        val n = Notification.Builder(this, "cam")
            .setContentTitle("AstraRover — caméra live")
            .setContentText("MJPEG servi sur :8081 (pull PC / push PC)")
            .setSmallIcon(android.R.drawable.ic_menu_camera)
            .setOngoing(true)
            .build()
        try {
            if (Build.VERSION.SDK_INT >= 34)
                startForeground(1, n, ServiceInfo.FOREGROUND_SERVICE_TYPE_CAMERA)
            else
                startForeground(1, n)
        } catch (_: Exception) {
            // permission caméra pas encore accordée : foreground simple
            try { startForeground(1, n) } catch (_: Exception) {}
        }
    }

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int = START_STICKY
}
