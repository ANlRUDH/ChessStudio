# Called from native code (JNI) by name: keep them even if minification is enabled.
-keep class com.chessstudio.android.NativeHttp { *; }
-keep class com.chessstudio.android.NativeBridge { *; }
-keepclassmembers class * {
    @android.webkit.JavascriptInterface <methods>;
}
