# The JavaScript bridge is called by name from the web UI.
-keepclassmembers class app.tidemark.android.NativeBridge {
    @android.webkit.JavascriptInterface <methods>;
}
