import java.io.File
import java.io.FileInputStream
import java.util.Properties

plugins {
    id("com.android.application")
    // The Flutter Gradle Plugin must be applied after the Android and Kotlin Gradle plugins.
    id("dev.flutter.flutter-gradle-plugin")
}

// Pick an NDK that is actually installed.  Flutter's default revision is not
// always present, and Gradle otherwise tries to download it mid-build.
val localProperties = Properties().apply {
    val f = rootProject.file("local.properties")
    if (f.exists()) FileInputStream(f).use { load(it) }
}
val sdkDir: String? = System.getenv("ANDROID_HOME")
    ?: System.getenv("ANDROID_SDK_ROOT")
    ?: localProperties.getProperty("sdk.dir")
val installedNdks: List<String> = sdkDir
    ?.let { File(it, "ndk").listFiles()?.filter { f -> f.isDirectory }?.map { f -> f.name } }
    ?.sorted()
    ?: emptyList()
val ndkOverride: String? = System.getenv("INFINIT_NDK_VERSION")?.takeIf { it.isNotBlank() }
    ?: installedNdks.lastOrNull()

android {
    namespace = "ir.infinit"
    compileSdk = flutter.compileSdkVersion
    ndkVersion = ndkOverride ?: flutter.ndkVersion

    // Release signing comes from key.properties and infinit-release.jks, which
    // stay local and git-ignored. Without them the release build falls back to
    // the debug key so `flutter run --release` still works during development.
    val keystoreProperties = Properties()
    val keystorePropertiesFile = rootProject.file("key.properties")
    val hasReleaseKey = keystorePropertiesFile.exists()
    if (hasReleaseKey) {
        FileInputStream(keystorePropertiesFile).use { keystoreProperties.load(it) }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }

    // The recognizer needs a 36 MB ONNX Runtime per ABI and a 31 MB model.
    // Compressed native libraries keep the download near the approved ~36 MB
    // growth; uncompressed they would add ~67 MB per split.
    packaging {
        jniLibs {
            useLegacyPackaging = true
        }
    }

    defaultConfig {
        // TODO: Specify your own unique Application ID (https://developer.android.com/studio/build/application-id.html).
        applicationId = "ir.infinit"
        // You can update the following values to match your application needs.
        // For more information, see: https://flutter.dev/to/review-gradle-config.
        minSdk = flutter.minSdkVersion
        targetSdk = flutter.targetSdkVersion
        // Uses the version code from pubspec.yaml. When using split APKs, 1000 * ABI_VERSION
        // is added automatically by Flutter. (https://developer.android.com/studio/build/configure-apk-splits#configure-APK-versions)
        // You can force using the value of versionCode by specifying the `-P force-version-code-ignoring-abi=true`
        // flag during build.
        versionCode = flutter.versionCode
        versionName = flutter.versionName
    }

    signingConfigs {
        if (hasReleaseKey) {
            create("release") {
                storeFile = rootProject.file(keystoreProperties.getProperty("storeFile"))
                storePassword = keystoreProperties.getProperty("storePassword")
                keyAlias = keystoreProperties.getProperty("keyAlias")
                keyPassword = keystoreProperties.getProperty("keyPassword")
                // v1 keeps older store checks happy; v2 is what Android 7+
                // verifies; v3 leaves room to rotate the key later.
                enableV1Signing = true
                enableV2Signing = true
                enableV3Signing = true
            }
        }
    }

    buildTypes {
        release {
            signingConfig = if (hasReleaseKey) {
                signingConfigs.getByName("release")
            } else {
                project.logger.warn(
                    "key.properties is missing: the release APK will be signed " +
                        "with the debug key and stores such as Myket will reject it."
                )
                signingConfigs.getByName("debug")
            }
        }
    }
}

kotlin {
    compilerOptions {
        jvmTarget = org.jetbrains.kotlin.gradle.dsl.JvmTarget.JVM_17
    }
}

flutter {
    source = "../.."
}

// ---------------------------------------------------------------------------
// Native engine (libodecore.so)
//
// Flutter only packages the shared libraries that already sit in jniLibs, so a
// plain `flutter build apk` used to produce an APK without the exact-arithmetic
// core — the app then reported "native engine unavailable" at runtime.  This
// task cross-compiles the C++ core with the NDK before every build and stages
// it for the ABIs below, so the APK is always self-contained.
//
//   skip it:            -Pinfinit.skipCore=true
//   limit the ABIs:     INFINIT_ANDROID_ABIS=arm64-v8a
// ---------------------------------------------------------------------------
// 64-bit only.  The exact engine needs __int128, which clang cannot compile for
// 32-bit ARM, so armeabi-v7a is not in the list and cannot be added back
// without a portable fallback in the discrete-mathematics workbenches.
val odeCoreAbis: String =
    System.getenv("INFINIT_ANDROID_ABIS") ?: "arm64-v8a,x86_64"
val skipOdeCore: Boolean = (project.findProperty("infinit.skipCore") as String?) == "true"

val buildOdeCoreAndroid by tasks.registering {
    group = "build"
    description = "Cross-compiles libodecore.so for Android and stages it in jniLibs."

    val script = rootProject.file("../../scripts/android/build_android.sh")
    val coreDir = rootProject.file("../../core")
    val jniDir = file("src/main/jniLibs")

    inputs.files(script)
    inputs.files(fileTree(coreDir) {
        include("CMakeLists.txt", "include/**", "src/**")
    })
    // The scanner lives outside core/ but is compiled into the same library,
    // so its sources must invalidate this task too.
    inputs.files(fileTree(rootProject.file("../../scanner")) {
        include("src/**")
    })
    inputs.property("abis", odeCoreAbis)
    // The recognizer switch changes what the script stages (ONNX Runtime next
    // to libodecore.so, INT8 weights into the asset folder) but no source file
    // changes, so without these inputs Gradle skips the task and a recognizer
    // build silently reuses an engine built without the runtime.
    inputs.property("recognizer", System.getenv("INFINIT_RECOGNIZER") ?: "0")
    inputs.files(fileTree(rootProject.file("../../scanner/data/model_v2")) {
        include("*.onnx", "vocab.txt")
    })
    inputs.files(fileTree(rootProject.file("../../scanner/third_party/onnxruntime")) {
        include("include/**")
    })
    inputs.files(fileTree(rootProject.file("../../assistant")) {
        include("CMakeLists.txt", "include/**", "src/**")
    })
    inputs.property("assistant", System.getenv("INFINIT_ASSISTANT") ?: "1")
    outputs.dir(jniDir)

    doLast {
        if (skipOdeCore) {
            logger.lifecycle("libodecore: skipped (-Pinfinit.skipCore=true)")
            return@doLast
        }
        if (!script.exists()) {
            throw GradleException("Missing build script: ${script.absolutePath}")
        }
        logger.lifecycle("libodecore: building for $odeCoreAbis")
        val process = ProcessBuilder("bash", script.absolutePath, "--core-only")
            .directory(rootProject.projectDir)
            .redirectErrorStream(true)
            .also { it.environment()["ABIS"] = odeCoreAbis.replace(',', ' ') }
            .start()
        process.inputStream.bufferedReader().useLines { lines ->
            lines.forEach { logger.lifecycle("  $it") }
        }
        val code = process.waitFor()
        if (code != 0) {
            throw GradleException(
                "libodecore.so could not be built for Android (exit code $code).\n" +
                    "Install the NDK and the host cmake/ninja, or run " +
                    "scripts/android/build_android.sh manually.",
            )
        }
    }
}

tasks.named("preBuild").configure { dependsOn(buildOdeCoreAndroid) }

// The Flutter bundle task tracks only the assets named by its depfiles.  The
// weights are staged into a directory that pubspec already declares, so the
// previous bundle's depfile never mentions them; switching the recognizer on
// would then reuse that bundle and ship a runtime without a model.  Make the
// switch and the weights inputs of the bundle, and stage before it runs.
val scannerModelDir = rootProject.file("../../scanner/data/model_v2")
tasks.configureEach {
    if (name.startsWith("compileFlutterBuild")) {
        inputs.property("infinitRecognizer", System.getenv("INFINIT_RECOGNIZER") ?: "0")
        inputs.files(rootProject.fileTree(scannerModelDir) {
            include("*.onnx", "vocab.txt")
        })
        dependsOn(buildOdeCoreAndroid)
    }
}

