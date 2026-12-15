package com.apoben.opendmt99

import java.nio.ByteBuffer
import java.nio.ByteOrder
import kotlin.math.abs
import kotlin.math.pow

data class MeterReading(
    val rxCount: Long = 0,
    val st: Int = 0,       // 0=NONE, 1=OK, 2=OL, 3=BUSY
    val mode: Int = 0,
    val unit: Int = 0,
    val decimals: Int = 0,
    val flags: Int = 0,    // bit0=HOLD, bit1=REL, bit2=HV!, bit3=SHORT
    val battery: Int = 0,
    val rawValue: Int = 0,
    val cfg1: Int = 0,
    val cfg2: Int = 0,
    val cfg3: Int = 0,     // bit0-1: tema üst bitleri, bit2-4: Oto-Tut süresi (sn), bit5: stil
    val timestampMs: Long = System.currentTimeMillis()
) {
    val isHold get() = (flags and 1) != 0
    val isRel get() = (flags and 2) != 0
    val isHv get() = (flags and 4) != 0
    val isShort get() = (flags and 8) != 0
    val isAutoHold get() = (flags and 16) != 0
    val splashIdx get() = (flags ushr 5) and 3
    val startLast get() = (flags and 128) != 0

    val hasCfg get() = (cfg2 and 0x80) != 0
    val wifiEn get() = !hasCfg || (cfg1 and 1) != 0
    val bleEn get() = !hasCfg || (cfg1 and 2) != 0
    val buzzerOn get() = !hasCfg || (cfg1 and 4) != 0
    val themeIdx get() = ((cfg1 ushr 3) and 3) or ((cfg3 and 3) shl 2)
    val autoHoldSec get() = ((cfg3 ushr 2) and 7).coerceIn(1, 5)
    val styleIdx get() = (cfg3 ushr 5) and 1
    val langIdx get() = (cfg1 ushr 5) and 1
    val fontIdx get() = (cfg1 ushr 6) and 1
    val viewIdx get() = ((cfg1 ushr 7) and 1) or (((cfg2 ushr 6) and 1) shl 1)
    val brightnessPct get() = if (hasCfg) ((cfg2 and 0x0F).coerceIn(1, 10) * 10) else 70
    val offMinIdx get() = (cfg2 ushr 4) and 3

    val modeName: String get() = MODES.getOrElse(mode) { "Otomatik" }
    val unitStr: String get() = UNITS.getOrElse(unit) { "" }

    val numericValue: Double? get() {
        if (st != 1) return null
        val scale = 10.0.pow(decimals.coerceIn(0, 4))
        return rawValue.toDouble() / scale
    }

    val formattedValue: String get() = when (st) {
        0 -> "----"
        2 -> "OL"
        3 -> "Ölçülüyor"
        else -> {
            val neg = rawValue < 0
            val a = abs(rawValue.toLong())
            val d = decimals.coerceIn(0, 4)
            if (d == 0) {
                if (neg) "-$a" else "$a"
            } else {
                val s = a.toString().padStart(d + 1, '0')
                val cut = s.length - d
                val out = s.substring(0, cut) + "." + s.substring(cut)
                if (neg) "-$out" else out
            }
        }
    }

    companion object {
        val MODES = arrayOf(
            "Otomatik", "DC Gerilim", "AC Gerilim", "DC Akım", "AC Akım",
            "Direnç", "Süreklilik", "Diyot", "Kapasite", "Frekans",
            "Doluluk", "Sıcaklık", "NCV", "Canlı Uç"
        )
        val UNITS = arrayOf(
            "", "V", "mV", "A", "mA", "µA", "Ω", "kΩ", "MΩ",
            "nF", "µF", "mF", "Hz", "kHz", "MHz", "%", "°C", "°F"
        )

        fun fromBleBytes(data: ByteArray): MeterReading? {
            if (data.size < 14) return null
            val bb = ByteBuffer.wrap(data).order(ByteOrder.LITTLE_ENDIAN)
            val st = data[0].toInt() and 0xFF
            val mode = data[1].toInt() and 0xFF
            val unit = data[2].toInt() and 0xFF
            val decimals = data[3].toInt() and 0xFF
            val flags = data[4].toInt() and 0xFF
            val battery = data[5].toInt() and 0xFF
            val value = bb.getInt(6)
            val rxCount = bb.getShort(10).toLong() and 0xFFFFL
            val cfg3 = data[12].toInt() and 0xFF
            val cfg1 = if (data.size >= 16) (data[14].toInt() and 0xFF) else 0
            val cfg2 = if (data.size >= 16) (data[15].toInt() and 0xFF) else 0
            return MeterReading(rxCount, st, mode, unit, decimals, flags, battery, value, cfg1, cfg2, cfg3)
        }
    }
}

data class LogEntry(
    val timestampMs: Long,
    val mode: String,
    val formatted: String,
    val unit: String,
    val flags: Int
)
