package app.tidemark.android

import android.Manifest
import android.annotation.SuppressLint
import android.content.Intent
import android.content.pm.PackageManager
import android.net.Uri
import android.os.Build
import android.os.Bundle
import android.webkit.WebSettings
import android.webkit.WebView
import androidx.activity.ComponentActivity
import androidx.core.content.ContextCompat
import androidx.webkit.WebViewAssetLoader
import androidx.webkit.WebViewClientCompat
import android.webkit.WebResourceRequest
import android.webkit.WebResourceResponse
import org.json.JSONObject

/**
 * Hosts the Tidemark companion UI, bundled in the APK so it opens instantly and
 * offline, and gives it a few native abilities through [NativeBridge]: QR
 * pairing, local reminder notifications, and text shared from other apps.
 */
class MainActivity : ComponentActivity() {
    private lateinit var web: WebView
    private var loaded = false
    private val pending = mutableListOf<String>()

    @SuppressLint("SetJavaScriptEnabled")
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        val loader = WebViewAssetLoader.Builder()
            .addPathHandler("/assets/", WebViewAssetLoader.AssetsPathHandler(this))
            .build()

        web = WebView(this).apply {
            settings.javaScriptEnabled = true
            settings.domStorageEnabled = true
            // The UI comes from https://appassets…, the desktop is plain HTTP on
            // the LAN or tailnet.
            settings.mixedContentMode = WebSettings.MIXED_CONTENT_ALWAYS_ALLOW
            setBackgroundColor(0xFF0A1322.toInt())
            webViewClient = object : WebViewClientCompat() {
                override fun shouldInterceptRequest(view: WebView, request: WebResourceRequest): WebResourceResponse? =
                    loader.shouldInterceptRequest(request.url)

                override fun onPageFinished(view: WebView, url: String) {
                    loaded = true
                    pending.forEach { view.evaluateJavascript(it, null) }
                    pending.clear()
                }
            }
            addJavascriptInterface(NativeBridge(this@MainActivity), "TidemarkNative")
        }
        setContentView(web)
        web.loadUrl("https://appassets.androidplatform.net/assets/web/index.html")

        if (Build.VERSION.SDK_INT >= 33 &&
            ContextCompat.checkSelfPermission(this, Manifest.permission.POST_NOTIFICATIONS) != PackageManager.PERMISSION_GRANTED
        ) requestPermissions(arrayOf(Manifest.permission.POST_NOTIFICATIONS), 1)

        handle(intent)
    }

    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        handle(intent)
    }

    private fun handle(intent: Intent?) {
        when (intent?.action) {
            Intent.ACTION_VIEW -> intent.data?.let { pairFrom(it) }
            Intent.ACTION_SEND -> intent.getStringExtra(Intent.EXTRA_TEXT)?.let {
                runJs("window.tidemarkQuickText && tidemarkQuickText(${JSONObject.quote(it)})")
            }
        }
    }

    fun pairFrom(uri: Uri) {
        if (uri.scheme != "tidemark" || uri.host != "pair") return
        val u = uri.getQueryParameter("u") ?: return
        val t = uri.getQueryParameter("t") ?: return
        val n = uri.getQueryParameter("n") ?: ""
        runJs("tidemarkPair(${JSONObject.quote(u)}, ${JSONObject.quote(t)}, ${JSONObject.quote(n)})")
    }

    fun runJs(script: String) = runOnUiThread {
        if (loaded) web.evaluateJavascript(script, null) else pending += script
    }

    @Deprecated("Back navigates inside the web UI first")
    override fun onBackPressed() {
        if (web.canGoBack()) web.goBack() else super.onBackPressed()
    }
}
