package app.tidemark.android

import android.net.Uri
import android.webkit.JavascriptInterface
import com.google.mlkit.vision.barcode.common.Barcode
import com.google.mlkit.vision.codescanner.GmsBarcodeScannerOptions
import com.google.mlkit.vision.codescanner.GmsBarcodeScanning

/** What the web UI can ask of the phone. Every method is called from JavaScript. */
class NativeBridge(private val activity: MainActivity) {

    @JavascriptInterface
    fun scanQr() {
        activity.runOnUiThread {
            val options = GmsBarcodeScannerOptions.Builder()
                .setBarcodeFormats(Barcode.FORMAT_QR_CODE)
                .build()
            GmsBarcodeScanning.getClient(activity, options).startScan()
                .addOnSuccessListener { code -> code.rawValue?.let { activity.pairFrom(Uri.parse(it)) } }
        }
    }

    /** Replaces the scheduled reminders with the list the desktop sent. */
    @JavascriptInterface
    fun scheduleReminders(json: String) {
        Reminders.schedule(activity.applicationContext, json)
    }
}
