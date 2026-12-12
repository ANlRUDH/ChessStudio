package com.chessstudio.android;

import android.annotation.SuppressLint;
import android.app.Activity;
import android.content.ActivityNotFoundException;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Intent;
import android.content.pm.ApplicationInfo;
import android.graphics.Insets;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.util.Log;
import android.view.Display;
import android.view.Gravity;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;
import android.webkit.ConsoleMessage;
import android.webkit.CookieManager;
import android.webkit.JavascriptInterface;
import android.webkit.ValueCallback;
import android.webkit.WebChromeClient;
import android.webkit.WebResourceRequest;
import android.webkit.WebSettings;
import android.webkit.WebView;
import android.webkit.WebViewClient;
import android.widget.FrameLayout;
import android.widget.TextView;
import android.window.OnBackInvokedCallback;
import android.window.OnBackInvokedDispatcher;

/**
 * Android counterpart of webview_host.cpp: a full-screen WebView showing the
 * Chess Studio UI served by the native server on http://127.0.0.1:&lt;port&gt;/.
 */
public class MainActivity extends Activity {
    private static final String TAG = "ChessStudio";
    private static final int REQUEST_PICK_FILE = 4201;

    private WebView webView;
    private TextView splash;
    private ValueCallback<Uri[]> pendingFileCallback;
    private int serverPort = -1;
    private Object backCallback; // OnBackInvokedCallback on Android 13+

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        FrameLayout root = new FrameLayout(this);
        root.setBackgroundColor(0xFF0C1015);

        webView = new WebView(this);
        webView.setBackgroundColor(0xFF0C1015);
        root.addView(webView, new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.MATCH_PARENT));

        splash = new TextView(this);
        splash.setText(R.string.starting);
        splash.setTextColor(0xFFB9C7D8);
        splash.setTextSize(15);
        splash.setGravity(Gravity.CENTER);
        splash.setPadding(48, 48, 48, 48);
        root.addView(splash, new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.MATCH_PARENT));

        setContentView(root);
        enableHighRefreshRate();
        setUpWindowInsets(root);
        configureWebView();
        registerBackHandling();
        startServer();
    }

    /** Request the highest display refresh rate (e.g. 120Hz/144Hz) supported at current resolution. */
    @SuppressWarnings("deprecation")
    private void enableHighRefreshRate() {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.M) return;
        try {
            Display display = (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R)
                    ? getDisplay()
                    : getWindowManager().getDefaultDisplay();
            if (display == null) return;
            Display.Mode cur = display.getMode();
            Display.Mode best = cur;
            for (Display.Mode m : display.getSupportedModes()) {
                if (m.getPhysicalWidth() == cur.getPhysicalWidth()
                        && m.getPhysicalHeight() == cur.getPhysicalHeight()
                        && m.getRefreshRate() > best.getRefreshRate() + 0.5f) {
                    best = m;
                }
            }
            if (best.getModeId() != cur.getModeId()) {
                WindowManager.LayoutParams lp = getWindow().getAttributes();
                lp.preferredDisplayModeId = best.getModeId();
                getWindow().setAttributes(lp);
            }
        } catch (Throwable ignored) {
            // Keep default refresh rate if device rejects mode switch.
        }
    }

    /** Draw edge-to-edge (enforced from Android 15) and keep the UI clear of bars, cutouts and the keyboard. */
    @SuppressWarnings("deprecation") // setDecorFitsSystemWindows: needed on Android 11-14, implied on 15+
    private void setUpWindowInsets(View root) {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.R) return; // older releases resize the window themselves
        getWindow().setDecorFitsSystemWindows(false);
        WindowInsetsController controller = getWindow().getInsetsController();
        if (controller != null) {
            controller.setSystemBarsAppearance(0, WindowInsetsController.APPEARANCE_LIGHT_STATUS_BARS
                    | WindowInsetsController.APPEARANCE_LIGHT_NAVIGATION_BARS);
        }
        root.setOnApplyWindowInsetsListener((v, insets) -> {
            Insets bars = insets.getInsets(WindowInsets.Type.systemBars()
                    | WindowInsets.Type.displayCutout()
                    | WindowInsets.Type.ime());
            v.setPadding(bars.left, bars.top, bars.right, bars.bottom);
            return WindowInsets.CONSUMED;
        });
    }

    @SuppressLint("SetJavaScriptEnabled")
    private void configureWebView() {
        WebSettings s = webView.getSettings();
        s.setJavaScriptEnabled(true);
        s.setDomStorageEnabled(true);                  // coach tone / mute preferences (localStorage)
        s.setMediaPlaybackRequiresUserGesture(false);  // Web Audio move sounds
        s.setAllowFileAccess(false);
        s.setSupportZoom(false);
        s.setBuiltInZoomControls(false);
        s.setDisplayZoomControls(false);
        s.setTextZoom(100);
        s.setCacheMode(WebSettings.LOAD_DEFAULT);       // local files are sent with no-store; flag images may cache
        webView.setOverScrollMode(View.OVER_SCROLL_NEVER);
        webView.setLayerType(View.LAYER_TYPE_HARDWARE, null);
        webView.addJavascriptInterface(new AndroidBridge(), "AndroidBridge");

        if ((getApplicationInfo().flags & ApplicationInfo.FLAG_DEBUGGABLE) != 0) {
            WebView.setWebContentsDebuggingEnabled(true); // chrome://inspect in debug builds
        }

        webView.setWebViewClient(new WebViewClient() {
            @Override
            public boolean shouldOverrideUrlLoading(WebView view, WebResourceRequest request) {
                Uri uri = request.getUrl();
                if ("127.0.0.1".equals(uri.getHost()) && uri.getPort() == serverPort) return false;
                try {
                    startActivity(new Intent(Intent.ACTION_VIEW, uri)); // external links open in the browser
                } catch (ActivityNotFoundException ignored) {
                    // nothing can open it
                }
                return true;
            }

            @Override
            public void onPageFinished(WebView view, String url) {
                splash.setVisibility(View.GONE);
            }
        });

        webView.setWebChromeClient(new WebChromeClient() {
            @Override
            public boolean onShowFileChooser(WebView view, ValueCallback<Uri[]> callback, FileChooserParams params) {
                if (pendingFileCallback != null) pendingFileCallback.onReceiveValue(null);
                pendingFileCallback = callback;
                // Engine binaries have no extension or MIME type on Android: offer every file.
                Intent pick = new Intent(Intent.ACTION_OPEN_DOCUMENT);
                pick.addCategory(Intent.CATEGORY_OPENABLE);
                pick.setType("*/*");
                try {
                    startActivityForResult(pick, REQUEST_PICK_FILE);
                    return true;
                } catch (ActivityNotFoundException e) {
                    pendingFileCallback = null;
                    return false;
                }
            }

            @Override
            public boolean onConsoleMessage(ConsoleMessage m) {
                Log.d(TAG, m.message() + " (" + m.sourceId() + ":" + m.lineNumber() + ")");
                return true;
            }
        });
    }

    private void startServer() {
        new Thread(() -> {
            try {
                int port = NativeBridge.ensureStarted(getApplicationContext());
                runOnUiThread(() -> loadUi(port));
            } catch (Throwable t) {
                Log.e(TAG, "startup failed", t);
                runOnUiThread(() -> splash.setText(getString(R.string.start_failed, String.valueOf(t.getMessage()))));
            }
        }, "chessstudio-start").start();
    }

    private void loadUi(int port) {
        if (isFinishing() || isDestroyed()) return;
        serverPort = port;
        String origin = "http://127.0.0.1:" + port;
        CookieManager cookies = CookieManager.getInstance();
        cookies.setAcceptCookie(true);
        cookies.setCookie(origin, "cs_token=" + NativeBridge.token() + "; Path=/; SameSite=Strict", ok -> {
            cookies.flush();
            webView.loadUrl(origin + "/");
        });
    }

    // ---- Back: close an open dialog first, otherwise keep running in the background ----

    private void registerBackHandling() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            OnBackInvokedCallback callback = this::handleBack;
            backCallback = callback;
            getOnBackInvokedDispatcher().registerOnBackInvokedCallback(
                    OnBackInvokedDispatcher.PRIORITY_DEFAULT, callback);
        }
    }

    @SuppressWarnings("deprecation")
    @Override
    public void onBackPressed() {
        handleBack(); // Android 12L and older
    }

    private void handleBack() {
        if (serverPort <= 0) {
            moveTaskToBack(true);
            return;
        }
        webView.evaluateJavascript("(window.__csAndroidBack && window.__csAndroidBack()) ? 'handled' : 'none'",
                result -> {
                    if (!"\"handled\"".equals(result)) moveTaskToBack(true);
                });
    }

    // ---- File picker result for <input type="file"> (Engines & Models page) ----

    @SuppressWarnings("deprecation")
    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        if (requestCode == REQUEST_PICK_FILE) {
            if (pendingFileCallback != null) {
                pendingFileCallback.onReceiveValue(WebChromeClient.FileChooserParams.parseResult(resultCode, data));
                pendingFileCallback = null;
            }
            return;
        }
        super.onActivityResult(requestCode, resultCode, data);
    }

    @Override
    protected void onResume() {
        super.onResume();
        webView.onResume();
    }

    @Override
    protected void onPause() {
        webView.onPause();
        super.onPause();
    }

    @Override
    protected void onDestroy() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU && backCallback != null) {
            getOnBackInvokedDispatcher().unregisterOnBackInvokedCallback((OnBackInvokedCallback) backCallback);
        }
        webView.destroy();
        super.onDestroy();
    }

    /** Exposed to the page as window.AndroidBridge (used by android.js). */
    private final class AndroidBridge {
        @JavascriptInterface
        public void copyText(String text) {
            runOnUiThread(() -> {
                ClipboardManager cm = getSystemService(ClipboardManager.class);
                if (cm != null) cm.setPrimaryClip(ClipData.newPlainText("Chess Studio", text));
            });
        }

        @JavascriptInterface
        public String bundledEngines() {
            return NativeBridge.bundledEngines(MainActivity.this);
        }
    }
}
