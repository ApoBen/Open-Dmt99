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
    val timestampMs: Long = System.currentTimeMillis()
) {
    val isHold get() = (flags and 1) != 0
    val isRel get() = (flags and 2) != 0
    val isHv get() = (flags and 4) != 0
    val isShort get() = (flags and 8) != 0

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
            val rxCount = bb.getInt(10).toLong() and 0xFFFFFFFFL
            return MeterReading(rxCount, st, mode, unit, decimals, flags, battery, value)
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
