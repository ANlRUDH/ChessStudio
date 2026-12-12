import java.net.HttpURLConnection
import java.net.URI

plugins {
    id("com.android.application")
}

// The Android app reuses the Windows app's code: ../src (C++ core), ../web (UI)
// and ../data (openings, endgame drills, Maia weights) from the repository root.
val repoRoot: File = rootProject.projectDir.parentFile

// ---- Chess Studio build options (see gradle.properties) ----
val bundleStockfish = providers.gradleProperty("chessstudio.bundleStockfish").getOrElse("true").toBoolean()
val stockfishTag = providers.gradleProperty("chessstudio.stockfishTag").getOrElse("sf_18")
val stockfishArm64 = providers.gradleProperty("chessstudio.stockfishArm64").getOrElse("armv8")
val stockfishArmv7 = providers.gradleProperty("chessstudio.stockfishArmv7").getOrElse("")

val generatedAssetsDir: File = layout.buildDirectory.dir("generated/chessstudio/assets").get().asFile
val generatedJniLibsDir: File = layout.buildDirectory.dir("generated/chessstudio/jniLibs").get().asFile
val stockfishDownloadDir: File = layout.buildDirectory.dir("chessstudio-downloads/stockfish-$stockfishTag").get().asFile

// abi -> Stockfish release build name (stockfish-android-<name>.tar)
val stockfishVariants: Map<String, String> = buildMap {
    if (bundleStockfish && stockfishArm64.isNotBlank()) put("arm64-v8a", stockfishArm64)
    if (bundleStockfish && stockfishArmv7.isNotBlank()) put("armeabi-v7a", stockfishArmv7)
}

android {
    namespace = "com.chessstudio.android"
    compileSdk = 36
    ndkVersion = "28.2.13676358"

    defaultConfig {
        applicationId = "com.chessstudio.android"
        minSdk = 26
        targetSdk = 36
        versionCode = 1
        versionName = "1.0"

        ndk {
            // x86_64 is only for the Android emulator (no bundled engine there).
            abiFilters += listOf("arm64-v8a", "armeabi-v7a", "x86_64")
        }
        externalNativeBuild {
            cmake {
                arguments += listOf("-DANDROID_STL=c++_static")
            }
        }
    }

    buildTypes {
        release {
            isMinifyEnabled = false
            proguardFiles(getDefaultProguardFile("proguard-android-optimize.txt"), "proguard-rules.pro")
            // Signed with the debug key so the release APK installs directly.
            // Replace with your own signing config before publishing.
            signingConfig = signingConfigs.getByName("debug")
        }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }

    externalNativeBuild {
        cmake {
            path = file("src/main/cpp/CMakeLists.txt")
            version = "3.22.1"
        }
    }

    packaging {
        jniLibs {
            // Engines ship as lib<name>.so executables. They must be extracted to
            // nativeLibraryDir: the only place Android 10+ lets an app execute files.
            useLegacyPackaging = true
        }
    }

    sourceSets {
        getByName("main") {
            assets.srcDir(generatedAssetsDir)
            // Only when bundling, so a libstockfish.so left by an earlier build is never packaged.
            if (stockfishVariants.isNotEmpty()) jniLibs.srcDir(generatedJniLibsDir)
        }
    }
}

// Copies the shared web UI and data files into the APK assets:
//   assets/web/*  <- ../web + src/main/web-overlay (android.css, android.js)
//   assets/data/* <- ../data (openings TSVs, endgames.json, maia-1500.pb.gz)
val prepareChessStudioAssets by tasks.registering(Sync::class) {
    into(generatedAssetsDir)
    from(File(repoRoot, "web")) { into("web") }
    from("src/main/web-overlay") { into("web") }
    from(File(repoRoot, "data")) {
        into("data")
        include("openings/*.tsv", "endgames.json", "maia-1500.pb.gz")
    }
}

val downloadStockfish by tasks.registering {
    description = "Downloads the official Stockfish Android build(s) from GitHub releases."
    val urls: Map<String, String> = stockfishVariants.values.associateWith { variant ->
        "https://github.com/official-stockfish/Stockfish/releases/download/$stockfishTag/stockfish-android-$variant.tar"
    }
    inputs.property("urls", urls)
    outputs.dir(stockfishDownloadDir)
    doLast {
        stockfishDownloadDir.mkdirs()
        urls.forEach { (variant, url) ->
            val target = File(stockfishDownloadDir, "stockfish-android-$variant.tar")
            if (target.isFile && target.length() > 0) return@forEach
            val part = File(stockfishDownloadDir, target.name + ".part")
            logger.lifecycle("Downloading $url")
            val conn = URI(url).toURL().openConnection() as HttpURLConnection
            conn.instanceFollowRedirects = true
            conn.connectTimeout = 30_000
            conn.readTimeout = 300_000
            conn.setRequestProperty("User-Agent", "chess-studio-android-build")
            val code = conn.responseCode
            if (code !in 200..299) {
                throw GradleException("HTTP $code while downloading $url (set chessstudio.bundleStockfish=false to build without it)")
            }
            conn.inputStream.use { input -> part.outputStream().use { input.copyTo(it) } }
            if (!part.renameTo(target)) throw GradleException("Could not write $target")
        }
    }
}

// Places the Stockfish executable at jniLibs/<abi>/libstockfish.so.
val bundleStockfishLibs by tasks.registering(Sync::class) {
    description = "Packages Stockfish as lib/<abi>/libstockfish.so (extracted to nativeLibraryDir on install)."
    dependsOn(downloadStockfish)
    into(generatedJniLibsDir)
    stockfishVariants.forEach { (abi, variant) ->
        from(tarTree(File(stockfishDownloadDir, "stockfish-android-$variant.tar"))) {
            include("**/stockfish-android-$variant")
            eachFile { path = "$abi/libstockfish.so" }
            includeEmptyDirs = false
        }
    }
}

tasks.named("preBuild") {
    dependsOn(prepareChessStudioAssets, bundleStockfishLibs)
}
