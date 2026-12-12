package com.chessstudio.android;

import android.content.Context;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.content.res.AssetManager;

import java.io.File;
import java.io.FileNotFoundException;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;

/**
 * Copies the bundled web UI and data files (APK assets "web" and "data") to
 * {@code <filesDir>/ChessStudio}, the folder the C++ server uses as both its asset
 * root and its user-data root (engines/, data/settings.json, data/my_games_db.json).
 *
 * The copy is refreshed after every install/update; user files are never touched
 * because the APK only contains the read-only files from the repository.
 */
final class AssetInstaller {
    private static final String PREFS = "chessstudio_assets";
    private static final String KEY_STAMP = "installed_update_time";

    private AssetInstaller() {}

    static File install(Context ctx) throws IOException {
        File root = new File(ctx.getFilesDir(), "ChessStudio");
        long stamp = packageUpdateTime(ctx);
        SharedPreferences prefs = ctx.getSharedPreferences(PREFS, Context.MODE_PRIVATE);
        boolean upToDate = prefs.getLong(KEY_STAMP, -1L) == stamp
                && new File(root, "web/index.html").isFile()
                && new File(root, "data/openings").isDirectory();
        if (!upToDate) {
            AssetManager am = ctx.getAssets();
            copyTree(am, "web", new File(root, "web"));
            copyTree(am, "data", new File(root, "data"));
            prefs.edit().putLong(KEY_STAMP, stamp).apply();
        }
        return root;
    }

    @SuppressWarnings("deprecation")
    private static long packageUpdateTime(Context ctx) {
        try {
            return ctx.getPackageManager().getPackageInfo(ctx.getPackageName(), 0).lastUpdateTime;
        } catch (PackageManager.NameNotFoundException e) {
            return 0L;
        }
    }

    private static void copyTree(AssetManager am, String assetPath, File dest) throws IOException {
        String[] children = am.list(assetPath);
        if (children != null && children.length > 0) {
            if (!dest.isDirectory() && !dest.mkdirs()) throw new IOException("Cannot create " + dest);
            for (String child : children) {
                copyTree(am, assetPath + "/" + child, new File(dest, child));
            }
            return;
        }
        // list() returns an empty array for files (and for empty folders).
        try (InputStream in = am.open(assetPath)) {
            File parent = dest.getParentFile();
            if (parent != null && !parent.isDirectory() && !parent.mkdirs()) {
                throw new IOException("Cannot create " + parent);
            }
            File tmp = new File(dest.getPath() + ".tmp");
            try (OutputStream out = new FileOutputStream(tmp)) {
                byte[] buf = new byte[64 * 1024];
                int n;
                while ((n = in.read(buf)) > 0) out.write(buf, 0, n);
            }
            if (!tmp.renameTo(dest)) {
                //noinspection ResultOfMethodCallIgnored
                dest.delete();
                if (!tmp.renameTo(dest)) throw new IOException("Cannot write " + dest);
            }
        } catch (FileNotFoundException emptyDir) {
            //noinspection ResultOfMethodCallIgnored
            dest.mkdirs();
        }
    }
}
