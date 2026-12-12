package com.chessstudio.android;

import android.content.Context;
import android.os.Build;

import java.io.File;
import java.security.SecureRandom;

/**
 * Owns the native Chess Studio server (libchessstudio.so: the shared C++ core from
 * ../src plus android_main.cpp). The server runs for the lifetime of the process,
 * so the Activity can be recreated without restarting engines or analysis.
 */
public final class NativeBridge {
    static {
        System.loadLibrary("chessstudio");
    }

    /** Same port the Windows build prefers; the server falls back to a free port. */
    private static final int PREFERRED_PORT = 19480;

    private static int port = -1;
    private static String token;

    private NativeBridge() {}

    /** Starts the server if needed (blocking: call off the UI thread) and returns its port. */
    static synchronized int ensureStarted(Context ctx) throws Exception {
        if (port > 0) return port;
        File root = AssetInstaller.install(ctx);
        if (token == null) token = newToken();
        int p = nativeStart(root.getAbsolutePath(), ctx.getApplicationInfo().nativeLibraryDir,
                Build.VERSION.SDK_INT, token, PREFERRED_PORT);
        if (p <= 0) throw new IllegalStateException("local server could not bind a port");
        port = p;
        return p;
    }

    /** Secret the WebView must send as the {@code cs_token} cookie. */
    static synchronized String token() {
        return token;
    }

    /** Engines packaged in the APK (lib<name>.so in nativeLibraryDir), e.g. "stockfish". */
    static String bundledEngines(Context ctx) {
        StringBuilder sb = new StringBuilder();
        File[] files = new File(ctx.getApplicationInfo().nativeLibraryDir).listFiles();
        if (files != null) {
            for (File f : files) {
                String n = f.getName();
                if (n.startsWith("lib") && n.endsWith(".so") && !n.equals("libchessstudio.so")) {
                    if (sb.length() > 0) sb.append(',');
                    sb.append(n, 3, n.length() - 3);
                }
            }
        }
        return sb.toString();
    }

    private static String newToken() {
        byte[] b = new byte[24];
        new SecureRandom().nextBytes(b);
        StringBuilder sb = new StringBuilder();
        for (byte x : b) sb.append(String.format("%02x", x));
        return sb.toString();
    }

    private static native int nativeStart(String rootDir, String nativeLibDir, int sdkInt, String token, int preferredPort);
}
