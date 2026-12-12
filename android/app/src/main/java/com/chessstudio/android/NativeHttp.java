package com.chessstudio.android;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URI;

/**
 * HTTPS transport used by the C++ core on Android (see android_main.cpp).
 *
 * The Windows build shells out to {@code curl.exe -fsSL --retry 2 --connect-timeout 15
 * -H "User-Agent: chess-studio"}; these methods follow the same rules: redirects are
 * followed, HTTP errors (4xx/5xx) count as failure, transient failures are retried
 * twice. Called from native background threads, never from the UI thread.
 */
public final class NativeHttp {
    private static final String USER_AGENT = "chess-studio";
    private static final int CONNECT_TIMEOUT_MS = 15_000;
    private static final int READ_TIMEOUT_MS = 60_000;
    private static final int ATTEMPTS = 3; // first try + 2 retries, like curl --retry 2

    private NativeHttp() {}

    /** Returns the response body (raw bytes), or null on failure. */
    public static byte[] getBytes(String url) {
        for (int attempt = 0; attempt < ATTEMPTS; attempt++) {
            HttpURLConnection conn = null;
            try {
                conn = open(url);
                int code = conn.getResponseCode();
                if (code >= 200 && code < 300) {
                    try (InputStream in = conn.getInputStream()) {
                        ByteArrayOutputStream out = new ByteArrayOutputStream();
                        copy(in, out);
                        return out.toByteArray();
                    }
                }
                if (!isTransient(code)) return null;
            } catch (IOException e) {
                // network error: retry
            } finally {
                if (conn != null) conn.disconnect();
            }
            backoff(attempt);
        }
        return null;
    }

    /** Streams the response body to destPath. Returns true on success. */
    public static boolean download(String url, String destPath) {
        File dest = new File(destPath);
        for (int attempt = 0; attempt < ATTEMPTS; attempt++) {
            HttpURLConnection conn = null;
            try {
                conn = open(url);
                int code = conn.getResponseCode();
                if (code >= 200 && code < 300) {
                    File parent = dest.getParentFile();
                    if (parent != null) parent.mkdirs();
                    try (InputStream in = conn.getInputStream(); OutputStream out = new FileOutputStream(dest)) {
                        copy(in, out);
                    }
                    return true;
                }
                if (!isTransient(code)) return false;
            } catch (IOException e) {
                // network error: retry
            } finally {
                if (conn != null) conn.disconnect();
            }
            //noinspection ResultOfMethodCallIgnored
            dest.delete();
            backoff(attempt);
        }
        return false;
    }

    private static HttpURLConnection open(String url) throws IOException {
        HttpURLConnection conn = (HttpURLConnection) URI.create(url).toURL().openConnection();
        conn.setConnectTimeout(CONNECT_TIMEOUT_MS);
        conn.setReadTimeout(READ_TIMEOUT_MS);
        conn.setInstanceFollowRedirects(true);
        conn.setRequestProperty("User-Agent", USER_AGENT);
        return conn;
    }

    private static boolean isTransient(int code) {
        return code == 408 || code == 429 || code >= 500;
    }

    private static void copy(InputStream in, OutputStream out) throws IOException {
        byte[] buf = new byte[64 * 1024];
        int n;
        while ((n = in.read(buf)) > 0) out.write(buf, 0, n);
    }

    private static void backoff(int attempt) {
        if (attempt + 1 >= ATTEMPTS) return;
        try {
            Thread.sleep(1000L * (attempt + 1));
        } catch (InterruptedException e) {
            Thread.currentThread().interrupt();
        }
    }
}
