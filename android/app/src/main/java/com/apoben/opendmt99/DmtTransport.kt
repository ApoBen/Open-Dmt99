package com.apoben.opendmt99

import android.annotation.SuppressLint
import android.bluetooth.*
import android.bluetooth.le.ScanCallback
import android.bluetooth.le.ScanFilter
import android.bluetooth.le.ScanResult
import android.bluetooth.le.ScanSettings
import android.content.Context
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import org.json.JSONObject
import java.io.ByteArrayOutputStream
import java.net.HttpURLConnection
import java.net.URL
import java.util.UUID

object OpenDmtUuids {
    val SERVICE: UUID = UUID.fromString("d9900001-0000-1000-8000-00805f9b34fb")
    val READING_CHAR: UUID = UUID.fromString("d9900002-0000-1000-8000-00805f9b34fb")
    val CMD_CHAR: UUID = UUID.fromString("d9900003-0000-1000-8000-00805f9b34fb")
    val CCCD: UUID = UUID.fromString("00002902-0000-1000-8000-00805f9b34fb")
}

class WifiClient {
    suspend fun fetchMeter(ip: String): Result<MeterReading> = withContext(Dispatchers.IO) {
        runCatching {
            val text = httpGet("http://$ip/meter", 2500)
            val j = JSONObject(text)
            MeterReading(
                rxCount = j.optLong("rx_count"),
                st = j.optInt("st"),
                mode = j.optInt("mode"),
                unit = j.optInt("unit"),
                decimals = j.optInt("decimals"),
                flags = j.optInt("flags"),
                battery = j.optInt("battery"),
                rawValue = j.optInt("value"),
                cfg1 = j.optInt("cfg1"),
                cfg2 = j.optInt("cfg2"),
                cfg3 = j.optInt("cfg3")
            )
        }
    }

    suspend fun fetchStatus(ip: String): Result<String> = withContext(Dispatchers.IO) {
        runCatching { httpGet("http://$ip/status", 3000) }
    }

    suspend fun sendCtrl(ip: String, key: Int, value: Int): Result<String> = withContext(Dispatchers.IO) {
        runCatching { httpGet("http://$ip/ctrl?k=$key&v=$value", 2500) }
    }

    suspend fun sendPad(ip: String, mask: Int): Result<String> = withContext(Dispatchers.IO) {
        runCatching { httpGet("http://$ip/pad?m=${mask and 0xFF}", 1500) }
    }

    data class ScreenResult(val bitmap: Bitmap, val bytes: Int, val elapsedMs: Long, val format: String)

    suspend fun fetchScreenshot(ip: String): Result<ScreenResult> = withContext(Dispatchers.IO) {
        runCatching {
            val t0 = System.currentTimeMillis()
            // Önce ultra-hızlı sıkıştırılmış /screenshot.rle dene (~10-16 KB, 0 Flash yazma)
            val rleConn = (URL("http://$ip/screenshot.rle").openConnection() as HttpURLConnection).apply {
                connectTimeout = 4000
                readTimeout = 10000
                requestMethod = "GET"
            }
            val rleBytes = try {
                if (rleConn.responseCode == 200) rleConn.inputStream.readBytes() else null
            } finally {
                rleConn.disconnect()
            }
            if (rleBytes != null && rleBytes.size >= 3) {
                val bmp = decodeRleRgb565(rleBytes)
                return@runCatching ScreenResult(bmp, rleBytes.size, System.currentTimeMillis() - t0, "RLE")
            }

            // Eski ESP32 sürümleri için /screenshot.bmp yedek
            val conn = (URL("http://$ip/screenshot.bmp").openConnection() as HttpURLConnection).apply {
                connectTimeout = 4000
                readTimeout = 12000
                requestMethod = "GET"
            }
            try {
                if (conn.responseCode != 200) error("HTTP ${conn.responseCode}")
                val bytes = conn.inputStream.readBytes()
                val bmp = BitmapFactory.decodeByteArray(bytes, 0, bytes.size)
                    ?: error("BMP çözümlenemedi (${bytes.size} B)")
                ScreenResult(bmp, bytes.size, System.currentTimeMillis() - t0, "BMP")
            } finally {
                conn.disconnect()
            }
        }
    }

    private fun decodeRleRgb565(data: ByteArray): Bitmap {
        val pixels = IntArray(320 * 240)
        var p = 0
        var i = 0
        while (i + 2 < data.size && p < pixels.size) {
            val cnt = data[i].toInt() and 0xFF
            if (cnt == 0) break
            val lo = data[i + 1].toInt() and 0xFF
            val hi = data[i + 2].toInt() and 0xFF
            val rgb565 = (hi shl 8) or lo
            val r = ((rgb565 ushr 11) and 0x1F) * 255 / 31
            val g = ((rgb565 ushr 5) and 0x3F) * 255 / 63
            val b = (rgb565 and 0x1F) * 255 / 31
            val argb = (0xFF shl 24) or (r shl 16) or (g shl 8) or b
            val end = (p + cnt).coerceAtMost(pixels.size)
            while (p < end) pixels[p++] = argb
            i += 3
        }
        return Bitmap.createBitmap(pixels, 320, 240, Bitmap.Config.ARGB_8888)
    }

    suspend fun uploadBinary(ip: String, endpoint: String, bytes: ByteArray): Result<String> =
        withContext(Dispatchers.IO) {
            runCatching {
                val conn = (URL("http://$ip$endpoint").openConnection() as HttpURLConnection).apply {
                    connectTimeout = 5000
                    readTimeout = 120000
                    requestMethod = "POST"
                    doOutput = true
                    setFixedLengthStreamingMode(bytes.size)
                    setRequestProperty("Content-Type", "application/octet-stream")
                }
                try {
                    conn.outputStream.use { it.write(bytes) }
                    val code = conn.responseCode
                    val stream = if (code in 200..299) conn.inputStream else conn.errorStream
                    val body = stream?.bufferedReader()?.readText()?.trim().orEmpty()
                    if (code !in 200..299) error("HTTP $code: $body")
                    body.ifEmpty { "OK" }
                } finally {
                    conn.disconnect()
                }
            }
        }

    private fun httpGet(url: String, timeoutMs: Int): String {
        val conn = (URL(url).openConnection() as HttpURLConnection).apply {
            connectTimeout = timeoutMs
            readTimeout = timeoutMs
            requestMethod = "GET"
        }
        try {
            if (conn.responseCode != 200) error("HTTP ${conn.responseCode}")
            return conn.inputStream.bufferedReader().readText()
        } finally {
            conn.disconnect()
        }
    }
}

@SuppressLint("MissingPermission")
class BleClient(
    private val context: Context,
    private val onState: (String, Boolean) -> Unit,
    private val onReading: (MeterReading) -> Unit
) {
    private val manager = context.getSystemService(Context.BLUETOOTH_SERVICE) as? BluetoothManager
    private val adapter get() = manager?.adapter
    private var gatt: BluetoothGatt? = null
    private var scanning = false

    private val scanCallback = object : ScanCallback() {
        override fun onScanResult(callbackType: Int, result: ScanResult) {
            val name = result.device.name ?: result.scanRecord?.deviceName ?: ""
            if (name == "Open-DMT99") {
                stopScan()
                onState("Open-DMT99 bulundu, bağlanıyor...", false)
                gatt = result.device.connectGatt(context, false, gattCallback, BluetoothDevice.TRANSPORT_LE)
            }
        }

        override fun onScanFailed(errorCode: Int) {
            scanning = false
            onState("BLE tarama hatası ($errorCode)", false)
        }
    }

    private val gattCallback = object : BluetoothGattCallback() {
        override fun onConnectionStateChange(g: BluetoothGatt, status: Int, newState: Int) {
            if (newState == BluetoothProfile.STATE_CONNECTED) {
                onState("BLE bağlandı, servisler keşfediliyor...", false)
                g.discoverServices()
            } else {
                onState("BLE bağlantısı kesildi", false)
                g.close()
                gatt = null
            }
        }

        override fun onServicesDiscovered(g: BluetoothGatt, status: Int) {
            val svc = g.getService(OpenDmtUuids.SERVICE)
            val ch = svc?.getCharacteristic(OpenDmtUuids.READING_CHAR)
            if (ch == null) {
                onState("Open-DMT99 GATT servisi bulunamadı", false)
                return
            }
            g.setCharacteristicNotification(ch, true)
            val cccd = ch.getDescriptor(OpenDmtUuids.CCCD)
            if (cccd != null) {
                cccd.value = BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE
                g.writeDescriptor(cccd)
            }
            onState("BLE bağlı (Open-DMT99)", true)
        }

        @Deprecated("Deprecated in Java")
        override fun onCharacteristicChanged(g: BluetoothGatt, c: BluetoothGattCharacteristic) {
            val bytes = c.value ?: return
            MeterReading.fromBleBytes(bytes)?.let(onReading)
        }
    }

    fun startScan() {
        val a = adapter
        if (a == null || !a.isEnabled) {
            onState("Bluetooth kapalı", false)
            return
        }
        disconnect()
        val scanner = a.bluetoothLeScanner ?: run {
            onState("BLE tarayıcı bulunamadı", false)
            return
        }
        scanning = true
        onState("Open-DMT99 aranıyor...", false)
        val settings = ScanSettings.Builder()
            .setScanMode(ScanSettings.SCAN_MODE_LOW_LATENCY)
            .build()
        scanner.startScan(emptyList<ScanFilter>(), settings, scanCallback)
    }

    fun stopScan() {
        if (!scanning) return
        scanning = false
        adapter?.bluetoothLeScanner?.stopScan(scanCallback)
    }

    fun disconnect() {
        stopScan()
        gatt?.disconnect()
        gatt?.close()
        gatt = null
    }

    @Suppress("DEPRECATION")
    fun writeCommand(payload: ByteArray): Boolean {
        val g = gatt ?: return false
        val ch = g.getService(OpenDmtUuids.SERVICE)?.getCharacteristic(OpenDmtUuids.CMD_CHAR) ?: return false
        ch.value = payload
        ch.writeType = BluetoothGattCharacteristic.WRITE_TYPE_NO_RESPONSE
        return g.writeCharacteristic(ch)
    }

    fun sendCtrl(key: Int, value: Int): Boolean =
        writeCommand(byteArrayOf(0x01, key.toByte(), value.toByte()))

    fun sendPad(mask: Int): Boolean =
        writeCommand(byteArrayOf(0x03, (mask and 0xFF).toByte()))

    fun provisionWifi(ssid: String, pass: String): Boolean {
        val sb = ssid.toByteArray(Charsets.UTF_8).take(32).toByteArray()
        val pb = pass.toByteArray(Charsets.UTF_8).take(60 - sb.size).toByteArray()
        val out = ByteArray(3 + sb.size + pb.size)
        out[0] = 0x02
        out[1] = sb.size.toByte()
        sb.copyInto(out, 2)
        out[2 + sb.size] = pb.size.toByte()
        pb.copyInto(out, 3 + sb.size)
        return writeCommand(out)
    }
}
