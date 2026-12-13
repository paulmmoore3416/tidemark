package app.tidemark.android

import android.app.AlarmManager
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import androidx.core.app.NotificationCompat
import org.json.JSONArray
import java.time.LocalDateTime
import java.time.ZoneId

/**
 * Local notifications for upcoming events and due tasks, so reminders fire on
 * the phone even when it can't reach the desktop. The list is refreshed every
 * time the app syncs, and survives reboots.
 */
object Reminders {
    private const val PREFS = "reminders"
    private const val CHANNEL = "reminders"

    fun schedule(context: Context, json: String) {
        val prefs = context.getSharedPreferences(PREFS, Context.MODE_PRIVATE)
        val alarms = context.getSystemService(AlarmManager::class.java)
        // Cancel what was scheduled before, then schedule the new list.
        prefs.getStringSet("codes", emptySet())!!.forEach { code ->
            alarms.cancel(pending(context, code.toInt(), "", ""))
        }
        val codes = mutableSetOf<String>()
        val list = runCatching { JSONArray(json) }.getOrNull() ?: return
        val now = System.currentTimeMillis()
        for (i in 0 until list.length()) {
            val item = list.getJSONObject(i)
            val at = runCatching {
                LocalDateTime.parse(item.getString("at").take(19)).atZone(ZoneId.systemDefault()).toInstant().toEpochMilli()
            }.getOrNull() ?: continue
            if (at < now) continue
            val code = item.getString("id").hashCode()
            val intent = pending(context, code, item.optString("title"), item.optString("body"))
            // A ten-minute window lets Android batch wake-ups; exact alarms need
            // a special permission that a journal app shouldn't ask for.
            alarms.setWindow(AlarmManager.RTC_WAKEUP, at, 60_000L, intent)
            codes += code.toString()
        }
        prefs.edit().putStringSet("codes", codes).putString("last", json).apply()
    }

    fun reschedule(context: Context) {
        context.getSharedPreferences(PREFS, Context.MODE_PRIVATE).getString("last", null)?.let { schedule(context, it) }
    }

    private fun pending(context: Context, code: Int, title: String, body: String): PendingIntent {
        val intent = Intent(context, ReminderReceiver::class.java)
            .putExtra("title", title).putExtra("body", body).putExtra("code", code)
        return PendingIntent.getBroadcast(context, code, intent, PendingIntent.FLAG_UPDATE_CURRENT or PendingIntent.FLAG_IMMUTABLE)
    }

    fun show(context: Context, code: Int, title: String, body: String) {
        val manager = context.getSystemService(NotificationManager::class.java)
        manager.createNotificationChannel(NotificationChannel(CHANNEL, "Reminders", NotificationManager.IMPORTANCE_HIGH))
        val open = PendingIntent.getActivity(
            context, 0, Intent(context, MainActivity::class.java), PendingIntent.FLAG_IMMUTABLE
        )
        val notification = NotificationCompat.Builder(context, CHANNEL)
            .setSmallIcon(R.drawable.ic_stat)
            .setContentTitle(title)
            .setContentText(body)
            .setContentIntent(open)
            .setAutoCancel(true)
            .build()
        runCatching { manager.notify(code, notification) }
    }
}

class ReminderReceiver : BroadcastReceiver() {
    override fun onReceive(context: Context, intent: Intent) {
        Reminders.show(context, intent.getIntExtra("code", 0), intent.getStringExtra("title") ?: "Tidemark", intent.getStringExtra("body") ?: "")
    }
}

class BootReceiver : BroadcastReceiver() {
    override fun onReceive(context: Context, intent: Intent) {
        if (intent.action == Intent.ACTION_BOOT_COMPLETED) Reminders.reschedule(context)
    }
}
