package ir.infinit

import android.content.ComponentName
import android.content.ContentValues
import android.content.Context
import android.content.Intent
import android.content.pm.PackageManager
import android.os.Build
import android.os.Environment
import android.provider.MediaStore
import androidx.core.content.FileProvider
import androidx.core.view.WindowCompat
import androidx.core.view.WindowInsetsCompat
import androidx.core.view.WindowInsetsControllerCompat
import io.flutter.embedding.android.FlutterActivity
import io.flutter.embedding.engine.FlutterEngine
import io.flutter.plugin.common.MethodChannel
import java.io.File
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale

class MainActivity : FlutterActivity() {
    private val channelName = "ir.infinit/settings"
    private val prefsName = "infinit_settings"
    private val legacyNotebookKey = "notebook_store"
    private val samplesKey = "scanner_samples"

    private companion object {
        const val CAPTURE_MAX_SAMPLES = 5000
        const val CAPTURE_MAX_BYTES = 32L * 1024 * 1024
    }

    private val inkSamplesKey = "ink_samples"
    private val boardKey = "board_ink"
    private val captureKey = "capture_enabled"
    private val captureCountKey = "capture_count"
    private var cameraPreview: CameraPreviewController? = null

    // LauncherIndigo is the only alias enabled in the manifest so a fresh
    // install has the default icon.  Every other alias starts disabled and is
    // enabled at runtime.  LauncherIndigoAlt is a runtime copy of the indigo
    // icon: the boot alias is disabled on the first switch and stays that way,
    // so returning to indigo uses the copy.  Aliases target the LauncherActivity
    // trampoline, so switching one never closes the running task and can happen
    // at once.
    private val bootAlias = "ir.infinit.LauncherIndigo"
    private val indigoAlias = "ir.infinit.LauncherIndigoAlt"
    private val runtimeAliases = listOf(
        indigoAlias,
        "ir.infinit.LauncherRose",
        "ir.infinit.LauncherOcean",
        "ir.infinit.LauncherEmerald",
        "ir.infinit.LauncherAmber",
        "ir.infinit.LauncherGraphite",
    )
    private val paletteAliases = mapOf(
        "rose" to "ir.infinit.LauncherRose",
        "ocean" to "ir.infinit.LauncherOcean",
        "emerald" to "ir.infinit.LauncherEmerald",
        "amber" to "ir.infinit.LauncherAmber",
        "graphite" to "ir.infinit.LauncherGraphite",
    )

    override fun configureFlutterEngine(flutterEngine: FlutterEngine) {
        super.configureFlutterEngine(flutterEngine)
        MethodChannel(flutterEngine.dartExecutor.binaryMessenger, channelName)
            .setMethodCallHandler { call, result ->
                val prefs = getSharedPreferences(prefsName, Context.MODE_PRIVATE)
                when (call.method) {
                    // The formula-recognition weights are bundled as Flutter
                    // assets, which live inside the APK.  ONNX Runtime needs
                    // real files, so Dart stages them here once per install.
                    "files_dir" -> result.success(filesDir.absolutePath)
                    // Notebook exports are staged under filesDir by Dart and
                    // copied here to Downloads/Infinit, which needs no storage
                    // permission on Android 10+. MediaStore renames clashes.
                    "save_export" -> {
                        val args = call.arguments as? Map<*, *>
                        val path = args?.get("path") as? String
                        val name = args?.get("name") as? String
                        val mime = (args?.get("mime") as? String)
                            ?: "application/octet-stream"
                        if (path == null || name == null) {
                            result.error("bad_args", "Expected path and name", null)
                        } else {
                            val saved = saveExport(path, name, mime)
                            if (saved == null) {
                                result.error("save_failed", "Could not save export", null)
                            } else {
                                result.success(saved)
                            }
                        }
                    }
                    "load" -> {
                        val values = HashMap<String, String>()
                        val excluded = setOf(
                            legacyNotebookKey,
                            samplesKey,
                            inkSamplesKey,
                            boardKey,
                        )
                        for ((key, value) in prefs.all) {
                            if (value != null && key !in excluded) {
                                values[key] = value.toString()
                            }
                        }
                        result.success(values)
                    }
                    // Used only by the one-time notebook migration to filesDir.
                    // The old blob is kept out of "load" so it never crosses
                    // the Binder IPC limit.
                    "load_legacy_notebook" -> {
                        result.success(prefs.getString(legacyNotebookKey, null))
                    }
                    "clear_legacy_notebook" -> {
                        prefs.edit().remove(legacyNotebookKey).apply()
                        result.success(null)
                    }
                    "save" -> {
                        val args = call.arguments as? Map<*, *>
                        if (args == null) {
                            result.error("bad_args", "Expected a map", null)
                            return@setMethodCallHandler
                        }
                        val editor = prefs.edit()
                        for ((key, value) in args) {
                            if (key is String && value is String) editor.putString(key, value)
                        }
                        editor.apply()
                        result.success(null)
                    }
                    "load_samples" -> {
                        result.success(prefs.getString(samplesKey, null))
                    }
                    "save_samples" -> {
                        val data = (call.arguments as? Map<*, *>)?.get("data") as? String
                        if (data == null) {
                            result.error("bad_args", "Expected base64 data", null)
                        } else {
                            prefs.edit().putString(samplesKey, data).apply()
                            result.success(null)
                        }
                    }
                    "clear_samples" -> {
                        prefs.edit().remove(samplesKey).apply()
                        result.success(null)
                    }
                    // Personal stroke prototypes for the handwriting path are a
                    // separate bank (§12A.5), so they get their own key.
                    "load_ink_samples" -> {
                        result.success(prefs.getString(inkSamplesKey, null))
                    }
                    "save_ink_samples" -> {
                        val data = (call.arguments as? Map<*, *>)?.get("data") as? String
                        if (data == null) {
                            result.error("bad_args", "Expected base64 data", null)
                        } else {
                            prefs.edit().putString(inkSamplesKey, data).apply()
                            result.success(null)
                        }
                    }
                    "clear_ink_samples" -> {
                        prefs.edit().remove(inkSamplesKey).apply()
                        result.success(null)
                    }
                    // The handwriting board's autosave. A separate key from
                    // the sample banks: it is a whole JSON snapshot, not a
                    // trained prototype export.
                    "load_board" -> {
                        result.success(prefs.getString(boardKey, null))
                    }
                    "save_board" -> {
                        val data = (call.arguments as? Map<*, *>)?.get("data") as? String
                        if (data == null) {
                            result.error("bad_args", "Expected board data", null)
                        } else {
                            prefs.edit().putString(boardKey, data).apply()
                            result.success(null)
                        }
                    }
                    "clear_board" -> {
                        prefs.edit().remove(boardKey).apply()
                        result.success(null)
                    }
                    // Opt-in handwriting corpus: strokes plus the expression the
                    // user confirmed, stored on the device only. It is the only
                    // training data the project may use, so the file has to be
                    // exportable and deletable without a network path.
                    "capture_enabled" -> {
                        result.success(prefs.getBoolean(captureKey, false))
                    }
                    "set_capture_enabled" -> {
                        val value =
                            (call.arguments as? Map<*, *>)?.get("value") as? Boolean ?: false
                        prefs.edit().putBoolean(captureKey, value).apply()
                        result.success(null)
                    }
                    "capture_count" -> {
                        if (!prefs.getBoolean(captureKey, false)) {
                            result.success(0)
                        } else {
                            result.success(prefs.getInt(captureCountKey, 0))
                        }
                    }
                    "capture_append" -> {
                        val data = (call.arguments as? Map<*, *>)?.get("data") as? String
                        if (data == null || !prefs.getBoolean(captureKey, false)) {
                            result.success(false)
                            return@setMethodCallHandler
                        }
                        val file = captureFile()
                        val full = prefs.getInt(captureCountKey, 0) >= CAPTURE_MAX_SAMPLES ||
                            file.length() > CAPTURE_MAX_BYTES
                        if (full) {
                            result.success(false)
                            return@setMethodCallHandler
                        }
                        try {
                            file.parentFile?.mkdirs()
                            file.appendText(data + "\n")
                            prefs.edit()
                                .putInt(captureCountKey, prefs.getInt(captureCountKey, 0) + 1)
                                .apply()
                            result.success(true)
                        } catch (_: Exception) {
                            result.success(false)
                        }
                    }
                    "capture_export" -> {
                        result.success(exportCaptures())
                    }
                    "capture_clear" -> {
                        captureFile().delete()
                        prefs.edit().putInt(captureCountKey, 0).apply()
                        result.success(null)
                    }
                    // The study library is one HTML asset. Dart writes it to
                    // cache/study and hands the path here; the existing
                    // FileProvider shares it with the browser.
                    "study_cache_dir" -> result.success(cacheDir.absolutePath)
                    "open_study_site" -> {
                        val args = call.arguments as? Map<*, *>
                        val path = args?.get("path") as? String
                        val article = (args?.get("article") as? String)
                            ?: (args?.get("articleId") as? String)
                        val theme = args?.get("theme") as? String
                        if (path == null) {
                            result.error("bad_args", "Expected a file path", null)
                        } else {
                            result.success(openStudySite(path, article, theme))
                        }
                    }
                    "set_desktop_mode" -> {
                        applyDesktopMode(call.arguments as? Boolean ?: false)
                        result.success(null)
                    }
                    "set_launcher_icon" -> {
                        val palette = call.arguments as? String
                        if (palette == null) {
                            result.error("bad_args", "Expected a palette id", null)
                        } else {
                            result.success(applyLauncherIcon(palette))
                        }
                    }
                    else -> result.notImplemented()
                }
            }

        // The app owns the camera through Camera2; no system-camera intent.
        cameraPreview = CameraPreviewController(this, flutterEngine)
    }

    override fun onRequestPermissionsResult(
        requestCode: Int,
        permissions: Array<out String>,
        grantResults: IntArray,
    ) {
        super.onRequestPermissionsResult(requestCode, permissions, grantResults)
        cameraPreview?.onPermissionResult(requestCode, grantResults)
    }

    override fun onDestroy() {
        cameraPreview?.dispose()
        cameraPreview = null
        super.onDestroy()
    }

    private fun captureFile(): File = File(filesDir, "handwriting/samples.jsonl")

    // Copies a staged export into public Downloads/Infinit (API 29+) using
    // MediaStore, falling back to the app's external documents folder on
    // older releases where public writes would need a storage permission.
    private fun saveExport(path: String, name: String, mime: String): String? {
        return try {
            val source = File(path).canonicalFile
            val root = filesDir.canonicalFile
            if (!source.path.startsWith(root.path + File.separator) || !source.isFile) {
                return null
            }
            val safeName = name.replace(
                Regex("[\\\\/:*?\"<>|\\u0000-\\u001f]"),
                "_",
            ).ifBlank { "notebook" }
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q) {
                val values = ContentValues().apply {
                    put(MediaStore.Downloads.DISPLAY_NAME, safeName)
                    put(MediaStore.Downloads.MIME_TYPE, mime)
                    put(
                        MediaStore.Downloads.RELATIVE_PATH,
                        Environment.DIRECTORY_DOWNLOADS + "/Infinit",
                    )
                    put(MediaStore.Downloads.IS_PENDING, 1)
                }
                val resolver = contentResolver
                val uri = resolver.insert(
                    MediaStore.Downloads.EXTERNAL_CONTENT_URI,
                    values,
                ) ?: return null
                try {
                    resolver.openOutputStream(uri)?.use { out ->
                        source.inputStream().use { input -> input.copyTo(out) }
                    } ?: throw IllegalStateException("no output stream")
                    val done = ContentValues().apply {
                        put(MediaStore.Downloads.IS_PENDING, 0)
                    }
                    resolver.update(uri, done, null, null)
                    val display = resolver.query(
                        uri,
                        arrayOf(MediaStore.Downloads.DISPLAY_NAME),
                        null,
                        null,
                        null,
                    )?.use { cursor ->
                        if (cursor.moveToFirst()) cursor.getString(0) else null
                    } ?: safeName
                    "${Environment.DIRECTORY_DOWNLOADS}/Infinit/$display"
                } catch (error: Exception) {
                    resolver.delete(uri, null, null)
                    throw error
                }
            } else {
                val base = getExternalFilesDir(Environment.DIRECTORY_DOCUMENTS)
                    ?: filesDir
                val directory = File(base, "Infinit").apply { mkdirs() }
                val target = File(directory, safeName)
                source.copyTo(target, overwrite = true)
                target.absolutePath
            }
        } catch (_: Exception) {
            null
        }
    }

    // Serves the bundled study site through the same FileProvider as the
    // handwriting export. Only the app's cache/study directory is shareable.
    private fun openStudySite(
        path: String,
        article: String?,
        theme: String?,
    ): Boolean = try {
        val root = File(cacheDir, "study").canonicalFile
        val file = File(path).canonicalFile
        if (!file.path.startsWith(root.path + File.separator) || !file.isFile) {
            false
        } else {
            val base = FileProvider.getUriForFile(this, "$packageName.captures", file)
            val builder = base.buildUpon()
            if (!article.isNullOrBlank()) {
                // A browser may drop the fragment of a content URI; the query
                // parameter is the reliable copy for an in-app deep link.
                builder.appendQueryParameter("article", article)
                    .fragment("/article/$article")
            }
            if (!theme.isNullOrBlank()) {
                builder.appendQueryParameter("theme", theme)
            }
            val uri = builder.build()
            val view = Intent(Intent.ACTION_VIEW).apply {
                setDataAndType(uri, "text/html")
                addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION)
                addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)
            }
            val chooser = Intent.createChooser(view, null).apply {
                addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION)
                addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)
            }
            startActivity(chooser)
            true
        }
    } catch (_: Exception) {
        false
    }

    // Copies the corpus to the cache and hands it to the system share sheet, so
    // the owner can move it off a phone without a cable. Returns the path of the
    // copy, or null when there is nothing to share.
    private fun exportCaptures(): String? {
        val source = captureFile()
        if (!source.exists() || source.length() == 0L) return null
        return try {
            val dir = File(cacheDir, "captures").apply { mkdirs() }
            val stamp = SimpleDateFormat("yyyyMMdd-HHmmss", Locale.US).format(Date())
            val target = File(dir, "infinit-handwriting-$stamp.jsonl")
            source.copyTo(target, overwrite = true)
            val uri = FileProvider.getUriForFile(this, "$packageName.captures", target)
            val send = Intent(Intent.ACTION_SEND).apply {
                type = "text/plain"
                putExtra(Intent.EXTRA_STREAM, uri)
                addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION)
            }
            startActivity(Intent.createChooser(send, "handwriting samples"))
            target.absolutePath
        } catch (_: Exception) {
            null
        }
    }

    // Desktop mode is a full-window view, so the status bar only steals taps
    // from the scaled desktop header.  The legacy Flutter flags are ignored
    // on Android 15+, so use the insets controller directly.
    private fun applyDesktopMode(enabled: Boolean) {
        val controller = WindowCompat.getInsetsController(window, window.decorView)
        controller.systemBarsBehavior =
            WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
        if (enabled) {
            controller.hide(WindowInsetsCompat.Type.statusBars())
        } else {
            controller.show(WindowInsetsCompat.Type.statusBars())
        }
    }

    private fun applyLauncherIcon(palette: String): Boolean {
        val target = targetAlias(palette)
        val current = currentAlias()
        // The new alias is enabled before the old one is turned off, so the
        // package always keeps at least one launcher entry and the launcher
        // never shows it as disabled.
        return if (current == target) true else switchAlias(target, current)
    }

    private fun switchAlias(target: String, previous: String?): Boolean = try {
        val manager = packageManager
        setAliasState(manager, target, PackageManager.COMPONENT_ENABLED_STATE_ENABLED)
        if (previous != null && previous != target) {
            // A runtime alias's manifest default is disabled, so restoring that
            // default turns it off without an explicit disable request.  Only
            // LauncherIndigo, which is enabled in the manifest, needs an
            // explicit disable.
            val state = if (previous == bootAlias) {
                PackageManager.COMPONENT_ENABLED_STATE_DISABLED
            } else {
                PackageManager.COMPONENT_ENABLED_STATE_DEFAULT
            }
            setAliasState(manager, previous, state)
        }
        true
    } catch (error: Exception) {
        false
    }

    private fun targetAlias(palette: String): String {
        val alias = paletteAliases[palette]
        if (alias != null) return alias
        // Any unknown value, including "indigo", falls back to indigo.  Once
        // the boot alias has been disabled it must stay disabled, so use the
        // copy.
        return if (componentState(bootAlias) == PackageManager.COMPONENT_ENABLED_STATE_DISABLED) {
            indigoAlias
        } else {
            bootAlias
        }
    }

    private fun currentAlias(): String? {
        for (alias in runtimeAliases) {
            if (componentState(alias) == PackageManager.COMPONENT_ENABLED_STATE_ENABLED) return alias
        }
        return if (componentState(bootAlias) != PackageManager.COMPONENT_ENABLED_STATE_DISABLED) {
            bootAlias
        } else {
            null
        }
    }

    private fun componentState(alias: String): Int =
        packageManager.getComponentEnabledSetting(ComponentName(this, alias))

    // Skip aliases whose state already matches so a normal launch does not make
    // the launcher rebuild its entries.
    private fun setAliasState(manager: PackageManager, alias: String, state: Int) {
        val component = ComponentName(this, alias)
        if (manager.getComponentEnabledSetting(component) == state) return
        manager.setComponentEnabledSetting(component, state, PackageManager.DONT_KILL_APP)
    }
}
