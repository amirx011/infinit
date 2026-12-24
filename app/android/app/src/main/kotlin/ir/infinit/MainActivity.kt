package ir.infinit

import android.app.Activity
import android.app.ActivityManager
import android.content.ContentValues
import android.content.Context
import android.content.Intent
import android.content.pm.PackageManager
import android.net.Uri
import android.os.Build
import android.os.Environment
import android.os.Handler
import android.os.Looper
import android.os.StatFs
import android.os.SystemClock
import android.provider.MediaStore
import android.provider.OpenableColumns
import androidx.core.content.FileProvider
import androidx.core.view.WindowCompat
import androidx.core.view.WindowInsetsCompat
import androidx.core.view.WindowInsetsControllerCompat
import io.flutter.embedding.android.FlutterActivity
import io.flutter.embedding.engine.FlutterEngine
import io.flutter.plugin.common.EventChannel
import io.flutter.plugin.common.MethodChannel
import java.io.File
import java.io.FileOutputStream
import java.io.IOException
import java.io.InputStream
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale
import java.util.concurrent.Executors

class MainActivity : FlutterActivity() {
    private val channelName = "ir.infinit/settings"
    private val importChannelName = "ir.infinit/model_import"
    private val memoryChannelName = "ir.infinit/memory"
    private val importProgressChannelName = "ir.infinit/model_import/progress"
    private val prefsName = "infinit_settings"
    private val legacyNotebookKey = "notebook_store"
    private val samplesKey = "scanner_samples"

    private companion object {
        const val CAPTURE_MAX_SAMPLES = 5000
        const val CAPTURE_MAX_BYTES = 32L * 1024 * 1024
        const val PICK_GGUF_REQUEST = 4107
        const val MODEL_COPY_BUFFER_BYTES = 4 * 1024 * 1024
    }

    private val mainHandler = Handler(Looper.getMainLooper())
    private val importExecutor = Executors.newSingleThreadExecutor()
    private var importEventSink: EventChannel.EventSink? = null
    private var pendingPickResult: MethodChannel.Result? = null
    private var memoryChannel: MethodChannel? = null

    private val inkSamplesKey = "ink_samples"
    private val boardKey = "board_ink"
    private val captureKey = "capture_enabled"
    private val captureCountKey = "capture_count"
    private var cameraPreview: CameraPreviewController? = null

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
                    // Free space on the filesystem holding the model files.
                    // StatFs reads the app's private storage bucket directly;
                    // Dart's df fallback does not exist on Android.
                    "free_disk_space" -> {
                        val args = call.arguments as? Map<*, *>
                        val rawPath = (args?.get("path") as? String)?.trim()
                        val target = if (rawPath.isNullOrEmpty()) filesDir else File(rawPath)
                        try {
                            val probe = if (target.exists()) target else filesDir
                            result.success(StatFs(probe.absolutePath).availableBytes)
                        } catch (_: Exception) {
                            result.success(null)
                        }
                    }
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
                    "open_external_url" -> {
                        val args = call.arguments as? Map<*, *>
                        val url = args?.get("url") as? String
                        if (url.isNullOrBlank()) {
                            result.error("bad_args", "Expected a URL", null)
                        } else {
                            result.success(openExternalUrl(url))
                        }
                    }
                    "set_desktop_mode" -> {
                        applyDesktopMode(call.arguments as? Boolean ?: false)
                        result.success(null)
                    }
                    else -> result.notImplemented()
                }
            }

        EventChannel(
            flutterEngine.dartExecutor.binaryMessenger,
            importProgressChannelName,
        ).setStreamHandler(
            object : EventChannel.StreamHandler {
                override fun onListen(arguments: Any?, events: EventChannel.EventSink?) {
                    importEventSink = events
                }

                override fun onCancel(arguments: Any?) {
                    importEventSink = null
                }
            },
        )

        MethodChannel(flutterEngine.dartExecutor.binaryMessenger, importChannelName)
            .setMethodCallHandler { call, result ->
                when (call.method) {
                    // Android's file_selector plugin reads the whole document
                    // into memory before returning a path, which OOMs on a
                    // multi-gigabyte GGUF.  Return the SAF URI and let the
                    // streaming copy below read it in 4 MB chunks.
                    "pickGguf" -> pickGguf(result)
                    "copyUriToModelsDir" -> {
                        val args = call.arguments as? Map<*, *>
                        val uri = args?.get("uri") as? String
                        val destPath = args?.get("destPath") as? String
                        if (uri.isNullOrBlank() || destPath.isNullOrBlank()) {
                            result.error("bad_args", "Expected uri and destPath", null)
                        } else {
                            copyUriToModelsDir(uri, destPath, result)
                        }
                    }
                    else -> result.notImplemented()
                }
            }

        val secureKeys = SecureKeyStore(this)
        MethodChannel(flutterEngine.dartExecutor.binaryMessenger, SecureKeyStore.CHANNEL)
            .setMethodCallHandler { call, result ->
                val args = call.arguments as? Map<*, *>
                try {
                    when (call.method) {
                        "status" -> result.success(secureKeys.status())
                        "read" -> {
                            val key = args?.get("key") as? String
                            if (key.isNullOrBlank()) {
                                result.error("INVALID_ARGS", "key must not be empty", null)
                            } else {
                                result.success(secureKeys.read(key))
                            }
                        }
                        "write" -> {
                            val key = args?.get("key") as? String
                            val value = args?.get("value") as? String
                            if (key.isNullOrBlank() || value.isNullOrEmpty()) {
                                result.error("INVALID_ARGS", "key and value are required", null)
                            } else {
                                secureKeys.write(key, value)
                                result.success(null)
                            }
                        }
                        "delete" -> {
                            val key = args?.get("key") as? String
                            if (key.isNullOrBlank()) {
                                result.error("INVALID_ARGS", "key must not be empty", null)
                            } else {
                                secureKeys.delete(key)
                                result.success(null)
                            }
                        }
                        else -> result.notImplemented()
                    }
                } catch (error: Exception) {
                    result.error(
                        "SECURE_STORAGE_ERROR",
                        error.message ?: "secure storage operation failed",
                        null,
                    )
                }
            }

        memoryChannel = MethodChannel(
            flutterEngine.dartExecutor.binaryMessenger,
            memoryChannelName,
        ).also { channel ->
            channel.setMethodCallHandler { call, result ->
                when (call.method) {
                    // Real ActivityManager memory, CPU count and Vulkan support
                    // for the Dart ResourceProfile detector.  Values are in MiB.
                    "memory_info" -> {
                        try {
                            val info = ActivityManager.MemoryInfo()
                            val manager = getSystemService(Context.ACTIVITY_SERVICE) as ActivityManager
                            manager.getMemoryInfo(info)
                            val totalMb = (info.totalMem / (1024L * 1024L)).toInt()
                            val availMb = (info.availMem / (1024L * 1024L)).toInt()
                            val cores = Runtime.getRuntime().availableProcessors().coerceAtLeast(1)
                            val vulkan = Build.VERSION.SDK_INT >= Build.VERSION_CODES.N &&
                                packageManager.hasSystemFeature(PackageManager.FEATURE_VULKAN_HARDWARE_LEVEL)
                            result.success(
                                hashMapOf(
                                    "total_ram_mb" to totalMb,
                                    "avail_ram_mb" to availMb,
                                    "cpu_cores" to cores,
                                    "vulkan" to vulkan,
                                ),
                            )
                        } catch (error: Exception) {
                            result.error("memory_info_failed", error.message ?: "memory info unavailable", null)
                        }
                    }
                    else -> result.notImplemented()
                }
            }
        }

        // The app owns the camera through Camera2; no system-camera intent.
        cameraPreview = CameraPreviewController(this, flutterEngine)
    }

    @Suppress("DEPRECATION")
    override fun onActivityResult(requestCode: Int, resultCode: Int, data: Intent?) {
        super.onActivityResult(requestCode, resultCode, data)
        if (requestCode != PICK_GGUF_REQUEST) return
        val pending = pendingPickResult
        pendingPickResult = null
        if (pending == null) return
        if (resultCode != Activity.RESULT_OK || data?.data == null) {
            pending.success(null)
            return
        }
        val uri = data.data!!
        var name: String? = null
        var size: Long? = null
        try {
            contentResolver.query(
                uri,
                arrayOf(OpenableColumns.DISPLAY_NAME, OpenableColumns.SIZE),
                null,
                null,
                null,
            )?.use { cursor ->
                if (cursor.moveToFirst()) {
                    val nameIndex = cursor.getColumnIndex(OpenableColumns.DISPLAY_NAME)
                    if (nameIndex >= 0 && !cursor.isNull(nameIndex)) {
                        name = cursor.getString(nameIndex)
                    }
                    val sizeIndex = cursor.getColumnIndex(OpenableColumns.SIZE)
                    if (sizeIndex >= 0 && !cursor.isNull(sizeIndex)) {
                        size = cursor.getLong(sizeIndex)
                    }
                }
            }
        } catch (_: Exception) {
            // The stream copy still works without display metadata.
        }
        pending.success(
            hashMapOf<String, Any?>(
                "uri" to uri.toString(),
                "name" to name,
                "size" to size,
            ),
        )
    }

    private fun pickGguf(result: MethodChannel.Result) {
        if (pendingPickResult != null) {
            result.error("busy", "Another model picker is open", null)
            return
        }
        try {
            val intent = Intent(Intent.ACTION_OPEN_DOCUMENT).apply {
                addCategory(Intent.CATEGORY_OPENABLE)
                type = "*/*"
                addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION)
            }
            pendingPickResult = result
            startActivityForResult(intent, PICK_GGUF_REQUEST)
        } catch (error: Exception) {
            pendingPickResult = null
            result.error("pick_failed", error.message ?: "Could not open picker", null)
        }
    }

    private fun copyUriToModelsDir(
        uriText: String,
        destPath: String,
        result: MethodChannel.Result,
    ) {
        val modelsRoot = File(filesDir, "models").canonicalFile
        val dest = try {
            File(destPath).canonicalFile
        } catch (error: IOException) {
            result.error("bad_dest", error.message ?: "Invalid destination", null)
            return
        }
        if (!dest.path.startsWith(modelsRoot.path + File.separator)) {
            result.error("bad_dest", "Destination must be inside models/", null)
            return
        }
        val part = File(dest.path + ".part")
        val parsed = Uri.parse(uriText)
        importExecutor.execute {
            var input: InputStream? = null
            try {
                input = if (parsed.scheme == "file") {
                    File(parsed.path ?: throw IOException("missing file path")).inputStream()
                } else {
                    contentResolver.openInputStream(parsed)
                } ?: throw IOException("Content provider returned no stream")
                dest.parentFile?.mkdirs()
                if (part.exists()) part.delete()
                val total = queryUriSize(parsed)
                var received = 0L
                var lastEmit = 0L
                val buffer = ByteArray(MODEL_COPY_BUFFER_BYTES)
                FileOutputStream(part).use { output ->
                    while (true) {
                        val count = input.read(buffer)
                        if (count < 0) break
                        output.write(buffer, 0, count)
                        received += count
                        val now = SystemClock.elapsedRealtime()
                        if (now - lastEmit >= 100 || (total > 0 && received >= total)) {
                            emitImportProgress(dest.path, received, total)
                            lastEmit = now
                        }
                    }
                    output.flush()
                }
                if (dest.exists()) dest.delete()
                if (!part.renameTo(dest)) {
                    part.copyTo(dest, overwrite = true)
                    part.delete()
                }
                emitImportProgress(dest.path, received, total)
                mainHandler.post { result.success(dest.absolutePath) }
            } catch (error: Exception) {
                try {
                    if (part.exists()) part.delete()
                } catch (_: Exception) {
                    // Best effort cleanup of a failed import.
                }
                mainHandler.post {
                    result.error("copy_failed", error.message ?: "Copy failed", null)
                }
            } finally {
                try {
                    input?.close()
                } catch (_: Exception) {
                    // Ignore close failures.
                }
            }
        }
    }

    private fun queryUriSize(uri: Uri): Long {
        return try {
            contentResolver.query(uri, arrayOf(OpenableColumns.SIZE), null, null, null)
                ?.use { cursor ->
                    if (cursor.moveToFirst()) {
                        val index = cursor.getColumnIndex(OpenableColumns.SIZE)
                        if (index >= 0 && !cursor.isNull(index)) cursor.getLong(index) else -1L
                    } else {
                        -1L
                    }
                } ?: -1L
        } catch (_: Exception) {
            -1L
        }
    }

    private fun emitImportProgress(destPath: String, received: Long, total: Long) {
        val payload = hashMapOf<String, Any>(
            "destPath" to destPath,
            "receivedBytes" to received,
        )
        if (total > 0) payload["totalBytes"] = total
        mainHandler.post { importEventSink?.success(payload) }
    }

    override fun onRequestPermissionsResult(
        requestCode: Int,
        permissions: Array<out String>,
        grantResults: IntArray,
    ) {
        super.onRequestPermissionsResult(requestCode, permissions, grantResults)
        cameraPreview?.onPermissionResult(requestCode, grantResults)
    }

    override fun onTrimMemory(level: Int) {
        super.onTrimMemory(level)
        memoryChannel?.invokeMethod("onTrimMemory", level)
    }

    override fun onLowMemory() {
        super.onLowMemory()
        memoryChannel?.invokeMethod("onLowMemory", null)
    }

    override fun onDestroy() {
        memoryChannel = null

        cameraPreview?.dispose()
        cameraPreview = null
        pendingPickResult?.success(null)
        pendingPickResult = null
        importExecutor.shutdownNow()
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

    private fun openExternalUrl(url: String): Boolean = try {
        val uri = Uri.parse(url)
        val scheme = uri.scheme?.lowercase()
        if (scheme != "http" && scheme != "https") {
            false
        } else {
            val view = Intent(Intent.ACTION_VIEW, uri).apply {
                addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)
            }
            startActivity(view)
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

}
