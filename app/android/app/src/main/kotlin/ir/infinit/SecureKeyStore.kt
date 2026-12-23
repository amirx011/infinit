package ir.infinit

import android.content.Context
import android.security.keystore.KeyGenParameterSpec
import android.security.keystore.KeyProperties
import android.util.Base64
import java.security.KeyStore
import javax.crypto.Cipher
import javax.crypto.KeyGenerator
import javax.crypto.SecretKey
import javax.crypto.spec.GCMParameterSpec

/**
 * Android Keystore backed secret storage for provider API keys.
 *
 * Only AES-GCM ciphertext and its IV are kept in SharedPreferences; the key
 * itself never leaves the Android Keystore.  If the keystore is unavailable
 * the caller receives KEYRING_UNAVAILABLE and may opt into RAM-only storage.
 */
class SecureKeyStore(context: Context) {
    private val prefs = context.getSharedPreferences(PREFS_NAME, Context.MODE_PRIVATE)

    fun status(): Boolean = try {
        key()
        true
    } catch (_: Exception) {
        false
    }

    fun write(key: String, value: String) {
        if (key.isBlank()) throw IllegalArgumentException("key must not be empty")
        if (value.isEmpty()) throw IllegalArgumentException("value must not be empty")
        val cipher = Cipher.getInstance(TRANSFORMATION)
        cipher.init(Cipher.ENCRYPT_MODE, key())
        val iv = Base64.encodeToString(cipher.iv, Base64.NO_WRAP)
        val body = Base64.encodeToString(cipher.doFinal(value.toByteArray(Charsets.UTF_8)), Base64.NO_WRAP)
        prefs.edit().putString(key, "$iv:$body").apply()
    }

    fun read(key: String): String? {
        if (key.isBlank()) throw IllegalArgumentException("key must not be empty")
        val stored = prefs.getString(key, null) ?: return null
        val parts = stored.split(':', limit = 2)
        if (parts.size != 2) throw IllegalStateException("malformed stored secret")
        val cipher = Cipher.getInstance(TRANSFORMATION)
        val iv = Base64.decode(parts[0], Base64.NO_WRAP)
        cipher.init(Cipher.DECRYPT_MODE, key(), GCMParameterSpec(128, iv))
        val plain = cipher.doFinal(Base64.decode(parts[1], Base64.NO_WRAP))
        return String(plain, Charsets.UTF_8)
    }

    fun delete(key: String) {
        if (key.isBlank()) throw IllegalArgumentException("key must not be empty")
        prefs.edit().remove(key).apply()
    }

    private fun key(): SecretKey {
        val store = KeyStore.getInstance(ANDROID_KEYSTORE).apply { load(null) }
        val existing = store.getKey(ALIAS, null)
        if (existing is SecretKey) return existing
        val generator = KeyGenerator.getInstance(KeyProperties.KEY_ALGORITHM_AES, ANDROID_KEYSTORE)
        generator.init(
            KeyGenParameterSpec.Builder(
                ALIAS,
                KeyProperties.PURPOSE_ENCRYPT or KeyProperties.PURPOSE_DECRYPT,
            )
                .setBlockModes(KeyProperties.BLOCK_MODE_GCM)
                .setEncryptionPaddings(KeyProperties.ENCRYPTION_PADDING_NONE)
                .setKeySize(256)
                .setRandomizedEncryptionRequired(true)
                .build(),
        )
        return generator.generateKey()
    }

    companion object {
        const val CHANNEL = "ir.infinit/secure_keys"
        private const val ANDROID_KEYSTORE = "AndroidKeyStore"
        private const val ALIAS = "infinit_assistant_api_keys_v1"
        private const val PREFS_NAME = "infinit_secure_keys"
        private const val TRANSFORMATION = "AES/GCM/NoPadding"
    }
}
