package com.apoben.opendmt99

import android.Manifest
import android.content.Intent
import android.graphics.Bitmap
import android.graphics.Paint
import android.graphics.Typeface
import android.net.Uri
import android.os.Build
import android.os.Bundle
import android.view.InputDevice
import android.view.KeyEvent
import android.view.MotionEvent
import androidx.activity.ComponentActivity
import androidx.activity.compose.BackHandler
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.compose.setContent
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.gestures.awaitEachGesture
import androidx.compose.foundation.gestures.awaitFirstDown
import androidx.compose.foundation.gestures.waitForUpOrCancellation
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.BasicTextField
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.PathEffect
import androidx.compose.ui.graphics.SolidColor
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.StrokeJoin
import androidx.compose.ui.graphics.asImageBitmap
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.rememberTextMeasurer
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.core.content.FileProvider
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch
import org.json.JSONObject
import java.io.File
import java.io.FileOutputStream
import java.text.SimpleDateFormat
import java.util.*
import kotlin.math.abs

// Precision Instrument Dark Palette (Keysight / Tektronix inspired)
private val ChassisBg = Color(0xFF090C10)
private val PanelBg = Color(0xFF10151C)
private val DisplayBg = Color(0xFF05070A)
private val Hairline = Color(0xFF1E2631)
private val HairlineHi = Color(0xFF2E3A4A)
private val CyanTrace = Color(0xFF00D4FF)
private val AmberHold = Color(0xFFFFB020)
private val SignalGreen = Color(0xFF00E676)
private val FaultRed = Color(0xFFFF3B30)
private val InkMain = Color(0xFFEDF2F7)
private val InkMuted = Color(0xFF6B7785)
private val InkDim = Color(0xFF3A4451)

class MainActivity : ComponentActivity() {
    private val physPadMask = mutableIntStateOf(0)
    private var physAxisMask = 0
    private var physBtnMask = 0

    private fun keyCodeToBit(keyCode: Int): Int = when (keyCode) {
        KeyEvent.KEYCODE_BUTTON_A, KeyEvent.KEYCODE_BUTTON_R1, KeyEvent.KEYCODE_BUTTON_R2 -> 1 shl 0
        KeyEvent.KEYCODE_BUTTON_B, KeyEvent.KEYCODE_BUTTON_X -> 1 shl 1
        KeyEvent.KEYCODE_BUTTON_SELECT, KeyEvent.KEYCODE_BUTTON_L1 -> 1 shl 2
        KeyEvent.KEYCODE_BUTTON_START, KeyEvent.KEYCODE_BUTTON_Y -> 1 shl 3
        KeyEvent.KEYCODE_DPAD_UP -> 1 shl 4
        KeyEvent.KEYCODE_DPAD_DOWN -> 1 shl 5
        KeyEvent.KEYCODE_DPAD_LEFT -> 1 shl 6
        KeyEvent.KEYCODE_DPAD_RIGHT -> 1 shl 7
        else -> 0
    }

    override fun onKeyDown(keyCode: Int, event: KeyEvent): Boolean {
        val bit = keyCodeToBit(keyCode)
        if (bit != 0 && ((event.source and InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD ||
                (event.source and InputDevice.SOURCE_DPAD) == InputDevice.SOURCE_DPAD ||
                (event.source and InputDevice.SOURCE_JOYSTICK) == InputDevice.SOURCE_JOYSTICK)
        ) {
            physBtnMask = physBtnMask or bit
            physPadMask.intValue = physBtnMask or physAxisMask
            return true
        }
        return super.onKeyDown(keyCode, event)
    }

    override fun onKeyUp(keyCode: Int, event: KeyEvent): Boolean {
        val bit = keyCodeToBit(keyCode)
        if (bit != 0) {
            physBtnMask = physBtnMask and bit.inv()
            physPadMask.intValue = physBtnMask or physAxisMask
            return true
        }
        return super.onKeyUp(keyCode, event)
    }

    override fun onGenericMotionEvent(event: MotionEvent): Boolean {
        if ((event.source and InputDevice.SOURCE_JOYSTICK) == InputDevice.SOURCE_JOYSTICK &&
            event.action == MotionEvent.ACTION_MOVE
        ) {
            val x = event.getAxisValue(MotionEvent.AXIS_X).let { if (kotlin.math.abs(it) > 0.35f) it else event.getAxisValue(MotionEvent.AXIS_HAT_X) }
            val y = event.getAxisValue(MotionEvent.AXIS_Y).let { if (kotlin.math.abs(it) > 0.35f) it else event.getAxisValue(MotionEvent.AXIS_HAT_Y) }
            var am = 0
            if (y < -0.4f) am = am or (1 shl 4)
            if (y > 0.4f) am = am or (1 shl 5)
            if (x < -0.4f) am = am or (1 shl 6)
            if (x > 0.4f) am = am or (1 shl 7)
            if (am != physAxisMask) {
                physAxisMask = am
                physPadMask.intValue = physBtnMask or physAxisMask
            }
            return true
        }
        return super.onGenericMotionEvent(event)
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContent {
            MaterialTheme(
                colorScheme = darkColorScheme(
                    primary = CyanTrace,
                    background = ChassisBg,
                    surface = PanelBg,
                    onBackground = InkMain,
                    onSurface = InkMain
                )
            ) {
                OpenDmt99App(physPadMask = physPadMask.intValue)
            }
        }
    }
}

@Composable
fun OpenDmt99App(physPadMask: Int = 0) {
    val context = LocalContext.current
    val scope = rememberCoroutineScope()
    val wifi = remember { WifiClient() }

    var tab by remember { mutableIntStateOf(0) }
    var consoleOpen by remember { mutableStateOf(false) }
    var virtPadMask by remember { mutableIntStateOf(0) }
    var useBle by remember { mutableStateOf(true) }
    val prefs = remember { context.getSharedPreferences("open_dmt99", android.content.Context.MODE_PRIVATE) }
    var wifiIp by remember { mutableStateOf(prefs.getString("wifi_ip", "192.168.0.70") ?: "192.168.0.70") }
    var connLabel by remember { mutableStateOf("OFFLINE") }
    var connected by remember { mutableStateOf(false) }

    var reading by remember { mutableStateOf(MeterReading()) }
    val history = remember { mutableStateListOf<Double>() }
    var statMin by remember { mutableStateOf<Double?>(null) }
    var statMax by remember { mutableStateOf<Double?>(null) }
    var statSum by remember { mutableDoubleStateOf(0.0) }
    var statN by remember { mutableIntStateOf(0) }
    var lastMode by remember { mutableIntStateOf(-1) }

    var recording by remember { mutableStateOf(false) }
    val logs = remember { mutableStateListOf<LogEntry>() }

    var ssBitmap by remember { mutableStateOf<Bitmap?>(null) }
    var ssBusy by remember { mutableStateOf(false) }
    var ssInfo by remember { mutableStateOf("320x240 RGB565 · HAZIR") }

    var devVer by remember { mutableStateOf("--") }
    var devSlot by remember { mutableStateOf("--") }
    var devUptime by remember { mutableStateOf("--") }
    var devRx by remember { mutableStateOf("--") }
    var otaMsg by remember { mutableStateOf("") }
    var otaBusy by remember { mutableStateOf(false) }
    var otaEndpoint by remember { mutableStateOf("/ota/esp32") }

    fun onNewReading(r: MeterReading) {
        reading = r
        if (r.mode != lastMode) {
            lastMode = r.mode
            history.clear()
            statMin = null; statMax = null; statSum = 0.0; statN = 0
        }
        r.numericValue?.let { v ->
            history.add(v)
            if (history.size > 120) history.removeAt(0)
            statMin = if (statMin == null || v < statMin!!) v else statMin
            statMax = if (statMax == null || v > statMax!!) v else statMax
            statSum += v
            statN++
        }
        if (recording && r.st != 0) {
            logs.add(0, LogEntry(r.timestampMs, r.modeName, r.formattedValue, r.unitStr, r.flags))
            if (logs.size > 5000) logs.removeAt(logs.lastIndex)
        }
    }

    val bleClient = remember {
        BleClient(
            context = context,
            onState = { msg, ok -> connLabel = if (ok) "BLE · BAĞLI" else msg.uppercase(Locale.US); connected = ok },
            onReading = { r -> onNewReading(r) }
        )
    }

    DisposableEffect(Unit) { onDispose { bleClient.disconnect() } }

    val permLauncher = rememberLauncherForActivityResult(
        ActivityResultContracts.RequestMultiplePermissions()
    ) { granted ->
        if (granted.values.all { it }) {
            useBle = true
            bleClient.startScan()
        } else {
            connLabel = "BLE İZİN YOK"
        }
    }

    val otaPicker = rememberLauncherForActivityResult(
        ActivityResultContracts.GetContent()
    ) { uri: Uri? ->
        if (uri == null) return@rememberLauncherForActivityResult
        scope.launch {
            otaBusy = true
            otaMsg = "YÜKLENİYOR..."
            val bytes = context.contentResolver.openInputStream(uri)?.use { it.readBytes() }
            if (bytes == null || bytes.isEmpty()) {
                otaMsg = "DOSYA OKUNAMADI"
                otaBusy = false
                return@launch
            }
            val res = wifi.uploadBinary(wifiIp.trim(), otaEndpoint, bytes)
            otaMsg = res.fold(
                onSuccess = { "OK (${bytes.size} B) · $it" },
                onFailure = { "HATA · ${it.message}" }
            )
            otaBusy = false
        }
    }

    LaunchedEffect(Unit) {
        val perms = if (Build.VERSION.SDK_INT >= 31) {
            arrayOf(Manifest.permission.BLUETOOTH_SCAN, Manifest.permission.BLUETOOTH_CONNECT)
        } else {
            arrayOf(Manifest.permission.ACCESS_FINE_LOCATION)
        }
        permLauncher.launch(perms)
    }

    LaunchedEffect(useBle, wifiIp) {
        if (useBle) return@LaunchedEffect
        bleClient.disconnect()
        while (!useBle) {
            val res = wifi.fetchMeter(wifiIp.trim())
            res.onSuccess { r ->
                connected = true
                connLabel = "LAN · $wifiIp"
                onNewReading(r)
            }.onFailure {
                connected = false
                connLabel = "OFFLINE"
            }
            delay(250)
        }
    }

    // Fiziksel + sanal kol maskesi: Konsol ekranı kapalıyken de yalnızca bağlıyken gönderilir
    LaunchedEffect(physPadMask, virtPadMask, connected, useBle, wifiIp) {
        if (!connected) return@LaunchedEffect
        val mask = physPadMask or virtPadMask
        if (useBle) bleClient.sendPad(mask) else wifi.sendPad(wifiIp.trim(), mask)
    }
    // Bağlantı koptuğunda kolu bırak: cihazda takılı kalan tuş olmasın (en iyi çaba, hata yok sayılır)
    val linkWasUp = remember { mutableStateOf(false) }
    LaunchedEffect(connected) {
        if (connected) linkWasUp.value = true
        else if (linkWasUp.value) {
            linkWasUp.value = false
            if (useBle) bleClient.sendPad(0) else wifi.sendPad(wifiIp.trim(), 0)
        }
    }

    fun closeConsole() {
        consoleOpen = false
        virtPadMask = 0
    }
    BackHandler(enabled = consoleOpen) { closeConsole() }
    if (consoleOpen) {
        Column(
            modifier = Modifier
                .fillMaxSize()
                .background(ChassisBg)
                .statusBarsPadding()
                .navigationBarsPadding()
                .padding(12.dp),
            verticalArrangement = Arrangement.spacedBy(10.dp)
        ) {
            TechButton("◄ GERİ", CyanTrace, modifier = Modifier.fillMaxWidth()) { closeConsole() }
            Box(Modifier.weight(1f).fillMaxWidth()) {
                GamepadTab(
                    useBle = useBle,
                    connected = connected,
                    virtMask = virtPadMask,
                    physMask = physPadMask,
                    onBit = { bit, down ->
                        virtPadMask = if (down) virtPadMask or bit else virtPadMask and bit.inv()
                    }
                )
            }
        }
        return
    }

    Column(
        modifier = Modifier
            .fillMaxSize()
            .background(ChassisBg)
            .statusBarsPadding()
            .navigationBarsPadding()
    ) {
        // Üst Cihaz Durum Şeridi
        Row(
            modifier = Modifier
                .fillMaxWidth()
                .background(PanelBg)
                .padding(horizontal = 14.dp, vertical = 10.dp),
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.SpaceBetween
        ) {
            Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                Box(
                    modifier = Modifier
                        .size(8.dp)
                        .clip(CircleShape)
                        .background(if (connected) SignalGreen else InkDim)
                )
                Column {
                    Text(
                        "OPEN-DMT99",
                        color = InkMain,
                        fontSize = 14.sp,
                        fontWeight = FontWeight.Bold,
                        fontFamily = FontFamily.Monospace,
                        letterSpacing = 1.5.sp
                    )
                    Text(
                        connLabel,
                        color = if (connected) CyanTrace else InkMuted,
                        fontSize = 10.sp,
                        fontFamily = FontFamily.Monospace
                    )
                }
            }
            Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                // Hızlı BLE / LAN geçişi
                Row(
                    modifier = Modifier
                        .clip(RoundedCornerShape(4.dp))
                        .background(DisplayBg)
                        .border(1.dp, Hairline, RoundedCornerShape(4.dp))
                ) {
                    ModeChip("BLE", useBle) {
                        val perms = if (Build.VERSION.SDK_INT >= 31) {
                            arrayOf(Manifest.permission.BLUETOOTH_SCAN, Manifest.permission.BLUETOOTH_CONNECT)
                        } else {
                            arrayOf(Manifest.permission.ACCESS_FINE_LOCATION)
                        }
                        permLauncher.launch(perms)
                    }
                    ModeChip("LAN", !useBle) {
                        useBle = false
                        bleClient.disconnect()
                    }
                }
                BatteryIndicator(reading.battery)
            }
        }
        Box(Modifier.fillMaxWidth().height(1.dp).background(Hairline))

        // Ana İçerik Alanı
        Box(modifier = Modifier.weight(1f).fillMaxWidth().padding(12.dp)) {
            when (tab) {
                0 -> if (reading.viewIdx == 3) BigMeter(reading) else LiveMeterTab(
                    reading = reading,
                    history = history,
                    statMin = statMin,
                    statMax = statMax,
                    statAvg = if (statN > 0) statSum / statN else null,
                    onResetStats = {
                        history.clear(); statMin = null; statMax = null; statSum = 0.0; statN = 0
                    }
                )
                1 -> ScreenshotTab(
                    reading = reading,
                    statMin = statMin,
                    statMax = statMax,
                    statAvg = if (statN > 0) statSum / statN else null,
                    hwBitmap = ssBitmap,
                    busy = ssBusy,
                    info = ssInfo,
                    onCaptureHw = {
                        scope.launch {
                            ssBusy = true; ssInfo = "DONANIM YAKALANIYOR..."
                            val res = wifi.fetchScreenshot(wifiIp.trim())
                            res.onSuccess { sr ->
                                ssBitmap = sr.bitmap
                                ssInfo = "DONANIM 320x240 ${sr.format} · ${sr.elapsedMs} ms · ${sr.bytes / 1024} KB"
                            }.onFailure { e ->
                                ssInfo = "HATA · ${e.message}"
                            }
                            ssBusy = false
                        }
                    },
                    onClearHw = { ssBitmap = null; ssInfo = "CANLI SANAL EKRAN · 0 ms (BLE/LAN)" },
                    onShare = { useHw ->
                        val bmp = if (useHw && ssBitmap != null) {
                            ssBitmap!!
                        } else {
                            renderVirtualScreenBitmap(
                                reading,
                                statMin,
                                if (statN > 0) statSum / statN else null,
                                statMax
                            )
                        }
                        val f = File(context.cacheDir, "dmt99_${System.currentTimeMillis()}.png")
                        FileOutputStream(f).use { bmp.compress(Bitmap.CompressFormat.PNG, 100, it) }
                        val uri = FileProvider.getUriForFile(context, "${context.packageName}.fileprovider", f)
                        val intent = Intent(Intent.ACTION_SEND).apply {
                            type = "image/png"
                            putExtra(Intent.EXTRA_STREAM, uri)
                            addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION)
                        }
                        context.startActivity(Intent.createChooser(intent, "PNG Paylaş"))
                    }
                )
                2 -> DataloggerTab(
                    recording = recording,
                    logs = logs,
                    onToggle = { recording = !recording },
                    onClear = { logs.clear() },
                    onExportCsv = {
                        val f = File(context.cacheDir, "dmt99_log_${System.currentTimeMillis()}.csv")
                        f.bufferedWriter().use { w ->
                            w.write("timestamp_ms,mode,value,unit,flags\n")
                            logs.asReversed().forEach { e ->
                                w.write("${e.timestampMs},${e.mode},${e.formatted},${e.unit},${e.flags}\n")
                            }
                        }
                        val uri = FileProvider.getUriForFile(context, "${context.packageName}.fileprovider", f)
                        val intent = Intent(Intent.ACTION_SEND).apply {
                            type = "text/csv"
                            putExtra(Intent.EXTRA_STREAM, uri)
                            addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION)
                        }
                        context.startActivity(Intent.createChooser(intent, "CSV Dışa Aktar"))
                    }
                )
                3 -> DeviceOtaTab(
                    onOpenConsole = { consoleOpen = true },
                    reading = reading,
                    useBle = useBle,
                    wifiIp = wifiIp,
                    devVer = devVer,
                    devSlot = devSlot,
                    devUptime = devUptime,
                    devRx = devRx,
                    otaBusy = otaBusy,
                    otaMsg = otaMsg,
                    onIpChange = {
                        wifiIp = it
                        prefs.edit().putString("wifi_ip", it).apply()
                    },
                    onSendCtrl = { k, v ->
                        if (useBle) {
                            val ok = bleClient.sendCtrl(k, v)
                            otaMsg = if (ok) "BLE KOMUT OK ($k=$v)" else "BLE BAĞLI DEĞİL"
                        } else {
                            scope.launch {
                                val r = wifi.sendCtrl(wifiIp.trim(), k, v)
                                otaMsg = if (r.isSuccess) "LAN KOMUT OK ($k=$v)" else "KOMUT HATA"
                            }
                        }
                    },
                    onProvisionWifi = { ssid, pass ->
                        val ok = bleClient.provisionWifi(ssid.trim(), pass)
                        otaMsg = if (ok) "WI-FI BİLGİLERİ BLE İLE ESP32'YE KAYDEDİLDİ" else "ÖNCE BLE İLE BAĞLANIN"
                    },
                    onRefreshStatus = {
                        scope.launch {
                            wifi.fetchStatus(wifiIp.trim()).onSuccess { raw ->
                                runCatching {
                                    val j = JSONObject(raw)
                                    devVer = "${j.optString("ver", "--")} (${j.optInt("temp_c", 0)}°C)"
                                    devSlot = j.optString("slot", "--")
                                    devUptime = "${j.optLong("uptime_s", 0)} s"
                                    devRx = "${j.optLong("dmt_rx", 0)} pkt"
                                }
                            }.onFailure {
                                devVer = "OFFLINE"
                            }
                        }
                    },
                    onPickOta = { ep ->
                        otaEndpoint = ep
                        otaPicker.launch("*/*")
                    }
                )
            }
        }

        // Alt Teknik Sekme Çubuğu (Özel Vektör İkonlar, Sıfır Emoji)
        Box(Modifier.fillMaxWidth().height(1.dp).background(Hairline))
        Row(
            modifier = Modifier
                .fillMaxWidth()
                .background(PanelBg)
                .height(58.dp),
            verticalAlignment = Alignment.CenterVertically
        ) {
            val labels = listOf("ÖLÇÜM", "EKRAN", "KAYIT", "CİHAZ")
            labels.forEachIndexed { idx, label ->
                val active = tab == idx
                Column(
                    modifier = Modifier
                        .weight(1f)
                        .fillMaxHeight()
                        .clickable { tab = idx },
                    horizontalAlignment = Alignment.CenterHorizontally,
                    verticalArrangement = Arrangement.Center
                ) {
                    Box(
                        Modifier
                            .fillMaxWidth()
                            .height(2.dp)
                            .background(if (active) CyanTrace else Color.Transparent)
                    )
                    Spacer(Modifier.weight(1f))
                    TabVectorIcon(idx, if (active) CyanTrace else InkMuted)
                    Spacer(Modifier.height(4.dp))
                    Text(
                        label,
                        color = if (active) InkMain else InkMuted,
                        fontSize = 10.sp,
                        fontWeight = if (active) FontWeight.Bold else FontWeight.Medium,
                        fontFamily = FontFamily.Monospace,
                        letterSpacing = 0.8.sp
                    )
                    Spacer(Modifier.weight(1f))
                }
            }
        }
    }
}

@Composable
private fun ModeChip(text: String, active: Boolean, onClick: () -> Unit) {
    Box(
        modifier = Modifier
            .background(if (active) CyanTrace.copy(alpha = 0.18f) else Color.Transparent)
            .clickable(onClick = onClick)
            .padding(horizontal = 9.dp, vertical = 4.dp)
    ) {
        Text(
            text,
            color = if (active) CyanTrace else InkMuted,
            fontSize = 10.sp,
            fontWeight = FontWeight.Bold,
            fontFamily = FontFamily.Monospace
        )
    }
}

@Composable
private fun BatteryIndicator(pct: Int) {
    val clamped = pct.coerceIn(0, 100)
    val col = when {
        clamped <= 15 -> FaultRed
        clamped <= 30 -> AmberHold
        else -> SignalGreen
    }
    Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(5.dp)) {
        Canvas(modifier = Modifier.size(22.dp, 11.dp)) {
            drawRoundRect(
                color = InkMuted,
                topLeft = Offset(0f, 0f),
                size = Size(size.width - 3f, size.height),
                cornerRadius = CornerRadius(2f, 2f),
                style = Stroke(width = 1.5f)
            )
            drawRect(color = InkMuted, topLeft = Offset(size.width - 2.5f, size.height * 0.28f), size = Size(2.5f, size.height * 0.44f))
            val fillW = ((size.width - 7f) * clamped / 100f).coerceAtLeast(0f)
            if (fillW > 0f) {
                drawRect(color = col, topLeft = Offset(2f, 2f), size = Size(fillW, size.height - 4f))
            }
        }
        Text("$clamped%", color = InkMain, fontSize = 11.sp, fontFamily = FontFamily.Monospace)
    }
}

@Composable
private fun TabVectorIcon(index: Int, color: Color) {
    Canvas(modifier = Modifier.size(18.dp)) {
        val sw = 1.75.dp.toPx()
        val w = size.width
        val h = size.height
        when (index) {
            0 -> { // Osiloskop dalga formu
                val p = Path().apply {
                    moveTo(0f, h * 0.55f)
                    lineTo(w * 0.25f, h * 0.55f)
                    lineTo(w * 0.40f, h * 0.15f)
                    lineTo(w * 0.60f, h * 0.85f)
                    lineTo(w * 0.75f, h * 0.55f)
                    lineTo(w, h * 0.55f)
                }
                drawPath(p, color, style = Stroke(sw, cap = StrokeCap.Round, join = StrokeJoin.Round))
            }
            1 -> { // Ekran çerçevesi (viewfinder)
                drawRoundRect(color, Offset(1f, h * 0.15f), Size(w - 2f, h * 0.7f), CornerRadius(2f, 2f), style = Stroke(sw))
                drawCircle(color, radius = h * 0.16f, center = Offset(w * 0.5f, h * 0.5f), style = Stroke(sw))
            }
            2 -> { // Datalogger satırları
                for (i in 0..2) {
                    val y = h * (0.22f + i * 0.28f)
                    drawLine(color, Offset(1f, y), Offset(w - 1f, y), sw, StrokeCap.Round)
                }
            }
            3 -> { // Cihaz / Port bağlantısı
                drawRect(color, Offset(w * 0.2f, h * 0.2f), Size(w * 0.6f, h * 0.6f), style = Stroke(sw))
                drawLine(color, Offset(w * 0.5f, 0f), Offset(w * 0.5f, h * 0.2f), sw)
                drawLine(color, Offset(w * 0.5f, h * 0.8f), Offset(w * 0.5f, h), sw)
                drawLine(color, Offset(0f, h * 0.5f), Offset(w * 0.2f, h * 0.5f), sw)
                drawLine(color, Offset(w * 0.8f, h * 0.5f), Offset(w, h * 0.5f), sw)
            }
        }
    }
}

@Composable
private fun BigMeter(reading: MeterReading) {
    val danger = reading.isHv || reading.isShort
    val measurer = rememberTextMeasurer()
    val density = LocalDensity.current
    val valueStyle = TextStyle(
        fontSize = 100.sp,
        fontWeight = FontWeight.Bold,
        fontFamily = FontFamily.Monospace,
        fontFeatureSettings = "tnum"
    )
    val value = reading.formattedValue
    val status = when {
        reading.isShort -> "KISA DEVRE" to FaultRed
        reading.st == 2 -> "AŞIM" to FaultRed
        reading.st == 3 -> "ÖLÇÜYOR" to CyanTrace
        reading.st == 1 -> "TAMAM" to SignalGreen
        else -> "BEKLİYOR" to InkMuted
    }

    Column(
        modifier = Modifier
            .fillMaxSize()
            .clip(RoundedCornerShape(6.dp))
            .background(DisplayBg)
            .border(1.dp, if (danger) FaultRed else HairlineHi, RoundedCornerShape(6.dp))
            .padding(14.dp),
        verticalArrangement = Arrangement.spacedBy(8.dp)
    ) {
        Row(
            modifier = Modifier.fillMaxWidth(),
            horizontalArrangement = Arrangement.SpaceBetween,
            verticalAlignment = Alignment.CenterVertically
        ) {
            Text(
                reading.modeName.uppercase(Locale.US),
                color = CyanTrace,
                fontSize = 13.sp,
                fontWeight = FontWeight.Bold,
                fontFamily = FontFamily.Monospace,
                letterSpacing = 1.sp
            )
            Text(
                status.first,
                color = status.second,
                fontSize = 12.sp,
                fontWeight = FontWeight.Bold,
                fontFamily = FontFamily.Monospace
            )
        }

        // Değer, en geniş değere (-8.888) göre sığdırılır; basamak değişince boyut zıplamaz
        BoxWithConstraints(modifier = Modifier.fillMaxWidth().weight(1f), contentAlignment = Alignment.Center) {
            val maxW = with(density) { maxWidth.toPx() }
            val maxH = with(density) { maxHeight.toPx() }
            val ref = measurer.measure("-8.888", valueStyle).size
            val cur = measurer.measure(value, valueStyle).size
            val fitW = maxW * 100f / maxOf(ref.width, cur.width)
            val fitH = maxH * 100f / ref.height
            Text(
                value,
                color = if (danger) FaultRed else InkMain,
                style = valueStyle.copy(fontSize = minOf(fitW, fitH).coerceAtLeast(1f).sp),
                maxLines = 1,
                softWrap = false
            )
        }

        Text(
            reading.unitStr,
            color = if (danger) FaultRed else CyanTrace,
            fontSize = 26.sp,
            fontWeight = FontWeight.Bold,
            fontFamily = FontFamily.Monospace,
            modifier = Modifier.fillMaxWidth(),
            textAlign = androidx.compose.ui.text.style.TextAlign.End
        )

        Box(Modifier.fillMaxWidth().height(1.dp).background(Hairline))
        Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
            Annunciator("HV!", reading.isHv, FaultRed)
            Annunciator("HOLD", reading.isHold, AmberHold)
            Annunciator("REL", reading.isRel, SignalGreen)
            Annunciator("OTO-TUT", reading.isAutoHold, CyanTrace)
        }
    }
}

@Composable
private fun LiveMeterTab(
    reading: MeterReading,
    history: List<Double>,
    statMin: Double?,
    statMax: Double?,
    statAvg: Double?,
    onResetStats: () -> Unit
) {
    val danger = reading.isHv || reading.isShort
    Column(verticalArrangement = Arrangement.spacedBy(10.dp), modifier = Modifier.fillMaxSize()) {
        // Gömülü OLED Ölçüm Paneli
        Column(
            modifier = Modifier
                .fillMaxWidth()
                .clip(RoundedCornerShape(6.dp))
                .background(DisplayBg)
                .border(1.dp, if (danger) FaultRed else HairlineHi, RoundedCornerShape(6.dp))
                .padding(14.dp)
        ) {
            Row(modifier = Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceBetween, verticalAlignment = Alignment.CenterVertically) {
                Text(
                    reading.modeName.uppercase(Locale.US),
                    color = CyanTrace,
                    fontSize = 12.sp,
                    fontWeight = FontWeight.Bold,
                    fontFamily = FontFamily.Monospace,
                    letterSpacing = 1.sp
                )
                Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                    Annunciator("HOLD", reading.isHold, AmberHold)
                    Annunciator("REL", reading.isRel, SignalGreen)
                    Annunciator("HV!", reading.isHv, FaultRed)
                    if (reading.isShort) Annunciator("SHORT", true, FaultRed)
                }
            }

            Spacer(Modifier.height(6.dp))
            Row(
                modifier = Modifier.fillMaxWidth(),
                verticalAlignment = Alignment.Bottom,
                horizontalArrangement = Arrangement.End
            ) {
                Text(
                    text = reading.formattedValue,
                    color = if (danger) FaultRed else InkMain,
                    fontSize = 60.sp,
                    fontWeight = FontWeight.Bold,
                    fontFamily = FontFamily.Monospace,
                    maxLines = 1
                )
                Spacer(Modifier.width(8.dp))
                Text(
                    text = reading.unitStr,
                    color = if (danger) FaultRed else CyanTrace,
                    fontSize = 22.sp,
                    fontWeight = FontWeight.Bold,
                    fontFamily = FontFamily.Monospace,
                    modifier = Modifier.padding(bottom = 10.dp)
                )
            }

            Spacer(Modifier.height(10.dp))
            Box(Modifier.fillMaxWidth().height(1.dp).background(Hairline))
            Spacer(Modifier.height(8.dp))
            // Saf dijital alt telemetri satırı: PK-PK (MAX-MIN), RX paket sayacı, durum
            val pkpk = if (statMin != null && statMax != null) {
                String.format(Locale.US, "%.3f %s", statMax - statMin, reading.unitStr).trim()
            } else "---"
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.SpaceBetween,
                verticalAlignment = Alignment.CenterVertically
            ) {
                Text("PK-PK $pkpk", color = InkMuted, fontSize = 11.sp, fontFamily = FontFamily.Monospace)
                Text("RX #${reading.rxCount}", color = InkMuted, fontSize = 11.sp, fontFamily = FontFamily.Monospace)
            }
        }

        // Direnç modunda otomatik 4-Bant Renk Kodu + E24 + SMD Kartı
        val resInfo = remember(reading.mode, reading.st, reading.unit, reading.rawValue, reading.decimals) {
            computeResistorInfo(reading)
        }
        if (resInfo != null) {
            ResistorCodeCard(resInfo)
        }

        // Tek Şerit MİN / ORT / MAKS Tablosu
        Row(
            modifier = Modifier
                .fillMaxWidth()
                .clip(RoundedCornerShape(6.dp))
                .background(PanelBg)
                .border(1.dp, Hairline, RoundedCornerShape(6.dp))
                .height(IntrinsicSize.Min)
        ) {
            StatCell("MIN", statMin?.let { String.format(Locale.US, "%.3f", it) } ?: "---", Modifier.weight(1f))
            Box(Modifier.fillMaxHeight().width(1.dp).background(Hairline))
            StatCell("AVG", statAvg?.let { String.format(Locale.US, "%.3f", it) } ?: "---", Modifier.weight(1f))
            Box(Modifier.fillMaxHeight().width(1.dp).background(Hairline))
            StatCell("MAX", statMax?.let { String.format(Locale.US, "%.3f", it) } ?: "---", Modifier.weight(1f))
        }

        // Osiloskop Tarzı Canlı Trend Grafiği
        Column(
            modifier = Modifier
                .fillMaxWidth()
                .weight(1f)
                .clip(RoundedCornerShape(6.dp))
                .background(DisplayBg)
                .border(1.dp, Hairline, RoundedCornerShape(6.dp))
                .padding(10.dp)
        ) {
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.SpaceBetween,
                verticalAlignment = Alignment.CenterVertically
            ) {
                Text(
                    "TREND · ${history.size}/120",
                    color = InkMuted,
                    fontSize = 10.sp,
                    fontFamily = FontFamily.Monospace,
                    letterSpacing = 1.sp
                )
                Text(
                    "SIFIRLA",
                    color = CyanTrace,
                    fontSize = 10.sp,
                    fontWeight = FontWeight.Bold,
                    fontFamily = FontFamily.Monospace,
                    modifier = Modifier.clickable(onClick = onResetStats).padding(4.dp)
                )
            }
            Spacer(Modifier.height(4.dp))
            Box(modifier = Modifier.fillMaxSize()) {
                val minV = history.minOrNull()
                val maxV = history.maxOrNull()
                Canvas(modifier = Modifier.fillMaxSize()) {
                    val w = size.width
                    val h = size.height
                    val dash = PathEffect.dashPathEffect(floatArrayOf(4f, 6f), 0f)
                    for (i in 0..4) {
                        val y = h * i / 4f
                        drawLine(Hairline, Offset(0f, y), Offset(w, y), 1f, pathEffect = dash)
                    }
                    for (i in 1..7) {
                        val x = w * i / 8f
                        drawLine(Hairline, Offset(x, 0f), Offset(x, h), 1f, pathEffect = dash)
                    }
                    if (history.size >= 2 && minV != null && maxV != null) {
                        val span = (maxV - minV).let { if (it < 1e-6) 1.0 else it }
                        val linePath = Path()
                        val fillPath = Path()
                        history.forEachIndexed { i, v ->
                            val x = w * i / (history.size - 1).toFloat()
                            val y = h - ((v - minV) / span * (h - 14f) + 7f).toFloat()
                            if (i == 0) {
                                linePath.moveTo(x, y)
                                fillPath.moveTo(x, h)
                                fillPath.lineTo(x, y)
                            } else {
                                linePath.lineTo(x, y)
                                fillPath.lineTo(x, y)
                            }
                        }
                        fillPath.lineTo(w, h)
                        fillPath.close()
                        drawPath(
                            fillPath,
                            brush = Brush.verticalGradient(listOf(CyanTrace.copy(alpha = 0.22f), Color.Transparent))
                        )
                        drawPath(linePath, CyanTrace, style = Stroke(width = 2.dp.toPx(), join = StrokeJoin.Round))
                    }
                }
                if (maxV != null && minV != null) {
                    Text(
                        String.format(Locale.US, "%.2f", maxV),
                        color = InkMuted,
                        fontSize = 9.sp,
                        fontFamily = FontFamily.Monospace,
                        modifier = Modifier.align(Alignment.TopStart)
                    )
                    Text(
                        String.format(Locale.US, "%.2f", minV),
                        color = InkMuted,
                        fontSize = 9.sp,
                        fontFamily = FontFamily.Monospace,
                        modifier = Modifier.align(Alignment.BottomStart)
                    )
                }
            }
        }
    }
}

@Composable
private fun Annunciator(text: String, active: Boolean, activeColor: Color) {
    Box(
        modifier = Modifier
            .clip(RoundedCornerShape(3.dp))
            .background(if (active) activeColor.copy(alpha = 0.2f) else Color.Transparent)
            .border(1.dp, if (active) activeColor else InkDim, RoundedCornerShape(3.dp))
            .padding(horizontal = 5.dp, vertical = 1.dp)
    ) {
        Text(
            text,
            color = if (active) activeColor else InkDim,
            fontSize = 9.sp,
            fontWeight = FontWeight.Bold,
            fontFamily = FontFamily.Monospace
        )
    }
}

@Composable
private fun StatCell(label: String, value: String, modifier: Modifier) {
    Column(
        modifier = modifier.padding(vertical = 8.dp, horizontal = 6.dp),
        horizontalAlignment = Alignment.CenterHorizontally
    ) {
        Text(label, color = InkMuted, fontSize = 9.sp, fontFamily = FontFamily.Monospace, letterSpacing = 1.sp)
        Spacer(Modifier.height(2.dp))
        Text(value, color = InkMain, fontSize = 14.sp, fontWeight = FontWeight.SemiBold, fontFamily = FontFamily.Monospace)
    }
}

@Composable
private fun TechButton(
    text: String,
    accent: Color = CyanTrace,
    filled: Boolean = false,
    enabled: Boolean = true,
    modifier: Modifier = Modifier,
    onClick: () -> Unit
) {
    val borderCol = if (enabled) accent else InkDim
    val bgCol = if (filled && enabled) accent.copy(alpha = 0.2f) else PanelBg
    Box(
        modifier = modifier
            .clip(RoundedCornerShape(5.dp))
            .background(bgCol)
            .border(1.dp, borderCol, RoundedCornerShape(5.dp))
            .clickable(enabled = enabled, onClick = onClick)
            .padding(horizontal = 8.dp, vertical = 10.dp),
        contentAlignment = Alignment.Center
    ) {
        Text(
            text,
            color = if (enabled) (if (filled) accent else InkMain) else InkDim,
            fontSize = 11.sp,
            fontWeight = FontWeight.Bold,
            fontFamily = FontFamily.Monospace,
            letterSpacing = 0.4.sp,
            maxLines = 1,
            softWrap = false,
            overflow = TextOverflow.Ellipsis
        )
    }
}

private fun renderVirtualScreenBitmap(
    r: MeterReading,
    minV: Double?,
    avgV: Double?,
    maxV: Double?
): Bitmap {
    val w = 1280
    val h = 960
    val bmp = Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888)
    val c = android.graphics.Canvas(bmp)
    val bg = Paint().apply { color = android.graphics.Color.parseColor("#0D1520") }
    val pan = Paint().apply { color = android.graphics.Color.parseColor("#141F2E") }
    val line = Paint().apply { color = android.graphics.Color.parseColor("#24344A"); strokeWidth = 3f }
    val acc = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = android.graphics.Color.parseColor("#00D4FF")
        typeface = Typeface.MONOSPACE
        isFakeBoldText = true
    }
    val fg = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = if (r.isHv || r.isShort) android.graphics.Color.parseColor("#FF3B30")
        else android.graphics.Color.parseColor("#EDF2F7")
        typeface = Typeface.MONOSPACE
        isFakeBoldText = true
    }
    val dim = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = android.graphics.Color.parseColor("#7D8FA3")
        typeface = Typeface.MONOSPACE
    }

    c.drawRect(0f, 0f, w.toFloat(), h.toFloat(), bg)
    c.drawRect(0f, 0f, w.toFloat(), 132f, pan)
    c.drawLine(0f, 132f, w.toFloat(), 132f, line)

    // Üst şerit: Mod adı + Pil
    acc.textSize = 48f
    c.drawText(r.modeName.uppercase(Locale.US), 48f, 84f, acc)
    dim.textSize = 40f
    val batStr = "${r.battery}%"
    c.drawText(batStr, w - 48f - dim.measureText(batStr), 82f, dim)

    // Rozetler
    var bx = 48f
    val badges = buildList {
        if (r.isHold) add("HOLD")
        if (r.isRel) add("REL")
        if (r.isHv) add("HV!")
        if (r.isShort) add("KISA DEVRE")
    }
    acc.textSize = 34f
    for (b in badges) {
        c.drawText(b, bx, 210f, acc)
        bx += acc.measureText(b) + 36f
    }

    // Ana dijital değer + birim
    fg.textSize = 240f
    acc.textSize = 96f
    val unitW = acc.measureText(r.unitStr)
    val valW = fg.measureText(r.formattedValue)
    val rightEdge = w - 56f
    c.drawText(r.unitStr, rightEdge - unitW, 560f, acc)
    c.drawText(r.formattedValue, rightEdge - unitW - 28f - valW, 560f, fg)

    // Alt istatistik paneli (MIN / AVG / MAX)
    c.drawRect(0f, 740f, w.toFloat(), h.toFloat(), pan)
    c.drawLine(0f, 740f, w.toFloat(), 740f, line)
    val cols = listOf(
        "MIN" to (minV?.let { String.format(Locale.US, "%.3f", it) } ?: "---"),
        "AVG" to (avgV?.let { String.format(Locale.US, "%.3f", it) } ?: "---"),
        "MAX" to (maxV?.let { String.format(Locale.US, "%.3f", it) } ?: "---")
    )
    cols.forEachIndexed { idx, (k, v) ->
        val cx = (w / 3f) * idx + 48f
        dim.textSize = 34f
        c.drawText(k, cx, 804f, dim)
        fg.textSize = 52f
        c.drawText(v, cx, 882f, fg)
    }
    dim.textSize = 26f
    val ts = "OPEN-DMT99 · ${SimpleDateFormat("yyyy-MM-dd HH:mm:ss", Locale.US).format(Date())}"
    c.drawText(ts, w - 40f - dim.measureText(ts), 940f, dim)
    return bmp
}

@Composable
private fun ScreenshotTab(
    reading: MeterReading,
    statMin: Double?,
    statMax: Double?,
    statAvg: Double?,
    hwBitmap: Bitmap?,
    busy: Boolean,
    info: String,
    onCaptureHw: () -> Unit,
    onClearHw: () -> Unit,
    onShare: (Boolean) -> Unit
) {
    val showingHw = hwBitmap != null
    val liveBmp = remember(reading, statMin, statAvg, statMax) {
        renderVirtualScreenBitmap(reading, statMin, statAvg, statMax)
    }
    Column(verticalArrangement = Arrangement.spacedBy(10.dp), modifier = Modifier.fillMaxSize()) {
        Row(horizontalArrangement = Arrangement.spacedBy(8.dp), modifier = Modifier.fillMaxWidth()) {
            TechButton(
                text = "PNG PAYLAŞ (0 ms)",
                accent = SignalGreen,
                filled = true,
                modifier = Modifier.weight(1f),
                onClick = { onShare(showingHw) }
            )
            TechButton(
                text = if (busy) "ÇEKİLİYOR..." else "DONANIM SS",
                accent = CyanTrace,
                enabled = !busy,
                onClick = onCaptureHw
            )
        }
        Row(
            modifier = Modifier.fillMaxWidth(),
            horizontalArrangement = Arrangement.SpaceBetween,
            verticalAlignment = Alignment.CenterVertically
        ) {
            Text(
                if (showingHw) info else "CANLI SANAL EKRAN · 0 ms (BLE/LAN)",
                color = InkMuted,
                fontSize = 11.sp,
                fontFamily = FontFamily.Monospace
            )
            if (showingHw) {
                Text(
                    "CANLIYA DÖN",
                    color = CyanTrace,
                    fontSize = 10.sp,
                    fontWeight = FontWeight.Bold,
                    fontFamily = FontFamily.Monospace,
                    modifier = Modifier.clickable(onClick = onClearHw).padding(4.dp)
                )
            }
        }
        Box(
            modifier = Modifier
                .fillMaxWidth()
                .aspectRatio(320f / 240f)
                .clip(RoundedCornerShape(6.dp))
                .background(DisplayBg)
                .border(1.dp, HairlineHi, RoundedCornerShape(6.dp)),
            contentAlignment = Alignment.Center
        ) {
            Image(
                bitmap = (hwBitmap ?: liveBmp).asImageBitmap(),
                contentDescription = "DMT-99 Ekran",
                modifier = Modifier.fillMaxSize()
            )
        }
    }
}

@Composable
private fun DataloggerTab(
    recording: Boolean,
    logs: List<LogEntry>,
    onToggle: () -> Unit,
    onClear: () -> Unit,
    onExportCsv: () -> Unit
) {
    val fmt = remember { SimpleDateFormat("HH:mm:ss.S", Locale.US) }
    Column(verticalArrangement = Arrangement.spacedBy(10.dp), modifier = Modifier.fillMaxSize()) {
        Row(horizontalArrangement = Arrangement.spacedBy(8.dp), modifier = Modifier.fillMaxWidth()) {
            TechButton(
                text = if (recording) "DURDUR (${logs.size})" else "KAYIT BAŞLAT",
                accent = if (recording) FaultRed else SignalGreen,
                filled = true,
                modifier = Modifier.weight(1f),
                onClick = onToggle
            )
            TechButton("CSV", CyanTrace, enabled = logs.isNotEmpty(), onClick = onExportCsv)
            TechButton("SİL", InkMuted, enabled = logs.isNotEmpty(), onClick = onClear)
        }
        Column(
            modifier = Modifier
                .fillMaxSize()
                .clip(RoundedCornerShape(6.dp))
                .background(DisplayBg)
                .border(1.dp, Hairline, RoundedCornerShape(6.dp))
        ) {
            Row(
                modifier = Modifier.fillMaxWidth().background(PanelBg).padding(horizontal = 10.dp, vertical = 6.dp),
                horizontalArrangement = Arrangement.SpaceBetween
            ) {
                Text("ZAMAN", color = InkMuted, fontSize = 10.sp, fontFamily = FontFamily.Monospace)
                Text("MOD", color = InkMuted, fontSize = 10.sp, fontFamily = FontFamily.Monospace)
                Text("DEĞER", color = InkMuted, fontSize = 10.sp, fontFamily = FontFamily.Monospace)
            }
            Box(Modifier.fillMaxWidth().height(1.dp).background(Hairline))
            LazyColumn(modifier = Modifier.fillMaxSize().padding(horizontal = 10.dp)) {
                items(logs.take(300)) { e ->
                    Row(
                        modifier = Modifier.fillMaxWidth().padding(vertical = 5.dp),
                        horizontalArrangement = Arrangement.SpaceBetween
                    ) {
                        Text(fmt.format(Date(e.timestampMs)), color = InkMuted, fontSize = 11.sp, fontFamily = FontFamily.Monospace)
                        Text(e.mode, color = CyanTrace, fontSize = 11.sp, fontFamily = FontFamily.Monospace)
                        Text("${e.formatted} ${e.unit}", color = InkMain, fontSize = 12.sp, fontFamily = FontFamily.Monospace)
                    }
                    Box(Modifier.fillMaxWidth().height(0.5.dp).background(Hairline))
                }
            }
        }
    }
}

@Composable
private fun DeviceOtaTab(
    reading: MeterReading,
    onOpenConsole: () -> Unit,
    useBle: Boolean,
    wifiIp: String,
    devVer: String,
    devSlot: String,
    devUptime: String,
    devRx: String,
    otaBusy: Boolean,
    otaMsg: String,
    onIpChange: (String) -> Unit,
    onSendCtrl: (Int, Int) -> Unit,
    onProvisionWifi: (String, String) -> Unit,
    onRefreshStatus: () -> Unit,
    onPickOta: (String) -> Unit
) {
    var provSsid by remember { mutableStateOf("") }
    var provPass by remember { mutableStateOf("") }

    val langNames = arrayOf("Türkçe", "English")
    val themeNames = arrayOf("Lacivert", "Kağıt", "Turuncu", "Yeşil", "OLED", "Kırmızı", "Mor", "Amber", "Nane")
    val fontNames = arrayOf("walcf", "daecer")
    val offVals = intArrayOf(0, 5, 15, 30)
    val offNames = arrayOf("Kapalı", "5 dk", "15 dk", "30 dk")
    val splashNames = arrayOf("Göktürk", "Dalga", "Özel")
    val viewNames = arrayOf("Sade", "Mod listeli", "Grafik", "Büyük")
    val styleNames = arrayOf("Klasik", "Material")

    Column(
        verticalArrangement = Arrangement.spacedBy(12.dp),
        modifier = Modifier.fillMaxSize().verticalScroll(rememberScrollState())
    ) {
        // 1. Ölçüm Modu (3 geniş sütun, sıfır taşma, aktif mod vurgulu)
        Column(
            modifier = Modifier
                .fillMaxWidth()
                .clip(RoundedCornerShape(6.dp))
                .background(PanelBg)
                .border(1.dp, Hairline, RoundedCornerShape(6.dp))
                .padding(12.dp),
            verticalArrangement = Arrangement.spacedBy(8.dp)
        ) {
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.SpaceBetween,
                verticalAlignment = Alignment.CenterVertically
            ) {
                Text(
                    "ÖLÇÜM MODU (${if (useBle) "BLE" else "LAN"})",
                    color = CyanTrace,
                    fontSize = 10.sp,
                    fontWeight = FontWeight.Bold,
                    fontFamily = FontFamily.Monospace,
                    letterSpacing = 1.sp
                )
                Text(
                    reading.modeName.uppercase(Locale.US),
                    color = SignalGreen,
                    fontSize = 10.sp,
                    fontWeight = FontWeight.Bold,
                    fontFamily = FontFamily.Monospace
                )
            }
            val modeRows = listOf(
                listOf(Triple("OTOMATİK", 0x14, 0), Triple("DC VOLT", 0x0C, 1), Triple("AC VOLT", 0x0D, 2)),
                listOf(Triple("DİRENÇ", 0x0B, 5), Triple("SÜREKLİLİK", 0x8E, 6), Triple("DİYOT", 0x0E, 7)),
                listOf(Triple("KAPASİTE", 0x0A, 8), Triple("FREKANS", 0x0F, 9), Triple("SICAKLIK", 0x12, 11)),
                listOf(Triple("mA DC", 0x11, 3), Triple("A DC", 0x10, 3), Triple("NCV", 0x09, 12))
            )
            modeRows.forEach { row ->
                Row(horizontalArrangement = Arrangement.spacedBy(6.dp), modifier = Modifier.fillMaxWidth()) {
                    row.forEach { (lbl, wireId, mdIdx) ->
                        val active = when (wireId) {
                            0x14 -> reading.mode == 0
                            0x11 -> reading.mode == 3 && (reading.unit == 4 || reading.unit == 5)
                            0x10 -> reading.mode == 3 && reading.unit != 4 && reading.unit != 5
                            else -> reading.mode == mdIdx
                        }
                        TechButton(
                            text = lbl,
                            accent = if (active) CyanTrace else InkMuted,
                            filled = active,
                            modifier = Modifier.weight(1f)
                        ) { onSendCtrl(1, wireId) }
                    }
                }
            }
            Box(Modifier.fillMaxWidth().height(1.dp).background(Hairline))
            Row(horizontalArrangement = Arrangement.spacedBy(6.dp), modifier = Modifier.fillMaxWidth()) {
                TechButton(
                    text = if (reading.isHold) "HOLD: AÇIK" else "HOLD",
                    accent = if (reading.isHold) AmberHold else InkMuted,
                    filled = reading.isHold,
                    modifier = Modifier.weight(1f)
                ) { onSendCtrl(6, 1) }
                TechButton(
                    text = if (reading.isAutoHold) "OTO-TUT: AÇIK" else "OTO-TUT",
                    accent = if (reading.isAutoHold) CyanTrace else InkMuted,
                    filled = reading.isAutoHold,
                    modifier = Modifier.weight(1f)
                ) { onSendCtrl(6, 3) }
                TechButton(
                    text = if (reading.isRel) "REL: AÇIK" else "REL",
                    accent = if (reading.isRel) SignalGreen else InkMuted,
                    filled = reading.isRel,
                    modifier = Modifier.weight(1f)
                ) { onSendCtrl(6, 2) }
            }
        }

        // 2. Multimetre Ayarları (DMT-99 iç menüsüyle birebir tutarlı, canlı senkronize liste)
        Column(
            modifier = Modifier
                .fillMaxWidth()
                .clip(RoundedCornerShape(6.dp))
                .background(PanelBg)
                .border(1.dp, Hairline, RoundedCornerShape(6.dp))
                .padding(horizontal = 12.dp, vertical = 10.dp),
            verticalArrangement = Arrangement.spacedBy(0.dp)
        ) {
            Row(
                modifier = Modifier.fillMaxWidth().padding(bottom = 8.dp),
                horizontalArrangement = Arrangement.SpaceBetween,
                verticalAlignment = Alignment.CenterVertically
            ) {
                Text(
                    "MULTİMETRE AYARLARI",
                    color = CyanTrace,
                    fontSize = 10.sp,
                    fontWeight = FontWeight.Bold,
                    fontFamily = FontFamily.Monospace,
                    letterSpacing = 1.sp
                )
                Text(
                    if (reading.hasCfg) "SENKRONİZE" else "BEKLENİYOR",
                    color = if (reading.hasCfg) SignalGreen else InkDim,
                    fontSize = 9.sp,
                    fontFamily = FontFamily.Monospace
                )
            }
            SettingValueRow("Dil", langNames[reading.langIdx.coerceIn(0, 1)]) {
                onSendCtrl(7, (reading.langIdx + 1) % 2)
            }
            SettingValueRow("Tema", themeNames[reading.themeIdx.coerceIn(0, 8)]) {
                onSendCtrl(2, (reading.themeIdx + 1) % 9)
            }
            SettingValueRow("Yazı tipi", fontNames[reading.fontIdx.coerceIn(0, 1)]) {
                onSendCtrl(8, (reading.fontIdx + 1) % 2)
            }
            // Parlaklık satırı (- / %XX / +)
            Row(
                modifier = Modifier.fillMaxWidth().padding(vertical = 8.dp),
                horizontalArrangement = Arrangement.SpaceBetween,
                verticalAlignment = Alignment.CenterVertically
            ) {
                Text("Parlaklık", color = InkMain, fontSize = 13.sp, fontFamily = FontFamily.Monospace)
                Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    StepPill("-") {
                        val next = (reading.brightnessPct - 10).coerceAtLeast(10)
                        onSendCtrl(3, next)
                    }
                    Text(
                        "%${reading.brightnessPct}",
                        color = CyanTrace,
                        fontSize = 12.sp,
                        fontWeight = FontWeight.Bold,
                        fontFamily = FontFamily.Monospace,
                        modifier = Modifier.width(42.dp),
                        textAlign = androidx.compose.ui.text.style.TextAlign.Center
                    )
                    StepPill("+") {
                        val next = (reading.brightnessPct + 10).coerceAtMost(100)
                        onSendCtrl(3, next)
                    }
                }
            }
            Box(Modifier.fillMaxWidth().height(0.5.dp).background(Hairline))
            Row(
                modifier = Modifier.fillMaxWidth().padding(vertical = 8.dp),
                horizontalArrangement = Arrangement.SpaceBetween,
                verticalAlignment = Alignment.CenterVertically
            ) {
                Text("Oto-Tut süresi", color = InkMain, fontSize = 13.sp, fontFamily = FontFamily.Monospace)
                Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    StepPill("-") { onSendCtrl(14, (reading.autoHoldSec - 1).coerceAtLeast(1)) }
                    Text(
                        "${reading.autoHoldSec} sn",
                        color = CyanTrace,
                        fontSize = 12.sp,
                        fontWeight = FontWeight.Bold,
                        fontFamily = FontFamily.Monospace,
                        modifier = Modifier.width(42.dp),
                        textAlign = androidx.compose.ui.text.style.TextAlign.Center
                    )
                    StepPill("+") { onSendCtrl(14, (reading.autoHoldSec + 1).coerceAtMost(5)) }
                }
            }
            SettingValueRow("Otomatik kapanma", offNames[reading.offMinIdx.coerceIn(0, 3)]) {
                val nextIdx = (reading.offMinIdx + 1) % 4
                onSendCtrl(9, offVals[nextIdx])
            }
            SettingValueRow("Açılış modu", if (reading.startLast) "Son kullanılan" else "Otomatik") {
                onSendCtrl(10, if (reading.startLast) 0 else 1)
            }
            SettingValueRow("Açılış ekranı", splashNames[reading.splashIdx.coerceIn(0, 2)]) {
                onSendCtrl(11, (reading.splashIdx + 1) % 3)
            }
            SettingToggleRow("Bip sesi", reading.buzzerOn) {
                onSendCtrl(4, if (reading.buzzerOn) 0 else 1)
            }
            SettingValueRow("Görünüm", viewNames[reading.viewIdx.coerceIn(0, 3)]) {
                onSendCtrl(12, (reading.viewIdx + 1) % 4)
            }
            SettingValueRow("Stil", styleNames[reading.styleIdx]) {
                onSendCtrl(15, 1 - reading.styleIdx)
            }
            SettingValueRow("Konsol", "AÇ", onClick = onOpenConsole)
            SettingToggleRow("Wi-Fi", reading.wifiEn) {
                onSendCtrl(5, if (reading.wifiEn) 0 else 1)
            }
            SettingToggleRow("Bluetooth (BLE)", reading.bleEn, showDivider = false) {
                onSendCtrl(13, if (reading.bleEn) 0 else 1)
            }
        }

        // 2. BLE Üzerinden Wi-Fi Kurulumu (NVS Kayıt)
        Column(
            modifier = Modifier
                .fillMaxWidth()
                .clip(RoundedCornerShape(6.dp))
                .background(PanelBg)
                .border(1.dp, Hairline, RoundedCornerShape(6.dp))
                .padding(12.dp),
            verticalArrangement = Arrangement.spacedBy(8.dp)
        ) {
            Text("WI-FI KURULUMU (BLE → ESP32 FLASH)", color = InkMuted, fontSize = 10.sp, fontFamily = FontFamily.Monospace, letterSpacing = 1.sp)
            TechTextField(provSsid, { provSsid = it }, "Wi-Fi Ağ Adı (SSID)")
            TechTextField(provPass, { provPass = it }, "Wi-Fi Şifresi")
            TechButton("ESP32'YE KAYDET VE BAĞLAN (BLE)", SignalGreen, filled = true, enabled = provSsid.isNotBlank(), modifier = Modifier.fillMaxWidth()) {
                onProvisionWifi(provSsid, provPass)
            }
        }

        // 3. LAN & Cihaz Durumu
        Column(
            modifier = Modifier
                .fillMaxWidth()
                .clip(RoundedCornerShape(6.dp))
                .background(PanelBg)
                .border(1.dp, Hairline, RoundedCornerShape(6.dp))
                .padding(12.dp),
            verticalArrangement = Arrangement.spacedBy(8.dp)
        ) {
            Text("LAN ADRESİ", color = InkMuted, fontSize = 10.sp, fontFamily = FontFamily.Monospace, letterSpacing = 1.sp)
            Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                Box(Modifier.weight(1f)) { TechTextField(wifiIp, onIpChange, "192.168.0.70") }
                TechButton("SORGULA", CyanTrace, onClick = onRefreshStatus)
            }
            KeyValRow("ESP32 FW", devVer)
            KeyValRow("OTA SLOT", devSlot)
            KeyValRow("UPTIME", devUptime)
            KeyValRow("DMT-99 RX", devRx)
            KeyValRow("BLE GATT", "d9900001..03")
        }

        // 4. Kablosuz Firmware Güncelleme
        Column(
            modifier = Modifier
                .fillMaxWidth()
                .clip(RoundedCornerShape(6.dp))
                .background(PanelBg)
                .border(1.dp, Hairline, RoundedCornerShape(6.dp))
                .padding(12.dp),
            verticalArrangement = Arrangement.spacedBy(10.dp)
        ) {
            Text("KABLOSUZ FIRMWARE (OTA)", color = InkMuted, fontSize = 10.sp, fontFamily = FontFamily.Monospace, letterSpacing = 1.sp)
            Row(horizontalArrangement = Arrangement.spacedBy(8.dp), modifier = Modifier.fillMaxWidth()) {
                TechButton("DMT-99 .BIN", CyanTrace, filled = true, enabled = !otaBusy, modifier = Modifier.weight(1f)) {
                    onPickOta("/rvswd/flash")
                }
                TechButton("ESP32 .BIN", AmberHold, enabled = !otaBusy, modifier = Modifier.weight(1f)) {
                    onPickOta("/ota/esp32")
                }
            }
            if (otaMsg.isNotEmpty()) {
                Text(otaMsg, color = SignalGreen, fontSize = 11.sp, fontFamily = FontFamily.Monospace)
            }
        }
    }
}

@Composable
private fun TechTextField(value: String, onValueChange: (String) -> Unit, placeholder: String) {
    Box(
        modifier = Modifier
            .fillMaxWidth()
            .clip(RoundedCornerShape(4.dp))
            .background(DisplayBg)
            .border(1.dp, HairlineHi, RoundedCornerShape(4.dp))
            .padding(horizontal = 10.dp, vertical = 10.dp)
    ) {
        if (value.isEmpty()) {
            Text(placeholder, color = InkDim, fontSize = 13.sp, fontFamily = FontFamily.Monospace)
        }
        BasicTextField(
            value = value,
            onValueChange = onValueChange,
            singleLine = true,
            textStyle = TextStyle(color = InkMain, fontSize = 13.sp, fontFamily = FontFamily.Monospace),
            cursorBrush = SolidColor(CyanTrace),
            modifier = Modifier.fillMaxWidth()
        )
    }
}

@Composable
private fun KeyValRow(k: String, v: String) {
    Row(modifier = Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceBetween) {
        Text(k, color = InkMuted, fontSize = 11.sp, fontFamily = FontFamily.Monospace)
        Text(v, color = InkMain, fontSize = 11.sp, fontWeight = FontWeight.Medium, fontFamily = FontFamily.Monospace)
    }
}

@Composable
private fun SettingValueRow(label: String, value: String, showDivider: Boolean = true, onClick: () -> Unit) {
    Row(
        modifier = Modifier
            .fillMaxWidth()
            .clickable(onClick = onClick)
            .padding(vertical = 10.dp),
        horizontalArrangement = Arrangement.SpaceBetween,
        verticalAlignment = Alignment.CenterVertically
    ) {
        Text(label, color = InkMain, fontSize = 13.sp, fontFamily = FontFamily.Monospace)
        Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(6.dp)) {
            Text(
                value,
                color = CyanTrace,
                fontSize = 12.sp,
                fontWeight = FontWeight.Bold,
                fontFamily = FontFamily.Monospace,
                maxLines = 1,
                softWrap = false
            )
            Text(">", color = InkDim, fontSize = 12.sp, fontFamily = FontFamily.Monospace)
        }
    }
    if (showDivider) Box(Modifier.fillMaxWidth().height(0.5.dp).background(Hairline))
}

@Composable
private fun SettingToggleRow(label: String, isOn: Boolean, showDivider: Boolean = true, onClick: () -> Unit) {
    Row(
        modifier = Modifier
            .fillMaxWidth()
            .clickable(onClick = onClick)
            .padding(vertical = 9.dp),
        horizontalArrangement = Arrangement.SpaceBetween,
        verticalAlignment = Alignment.CenterVertically
    ) {
        Text(label, color = InkMain, fontSize = 13.sp, fontFamily = FontFamily.Monospace)
        Row(
            modifier = Modifier
                .clip(RoundedCornerShape(4.dp))
                .background(if (isOn) SignalGreen.copy(alpha = 0.16f) else DisplayBg)
                .border(1.dp, if (isOn) SignalGreen else HairlineHi, RoundedCornerShape(4.dp))
                .padding(horizontal = 10.dp, vertical = 4.dp),
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.spacedBy(6.dp)
        ) {
            Box(
                modifier = Modifier
                    .size(7.dp)
                    .clip(CircleShape)
                    .background(if (isOn) SignalGreen else InkDim)
            )
            Text(
                if (isOn) "AÇIK" else "KAPALI",
                color = if (isOn) SignalGreen else InkMuted,
                fontSize = 11.sp,
                fontWeight = FontWeight.Bold,
                fontFamily = FontFamily.Monospace
            )
        }
    }
    if (showDivider) Box(Modifier.fillMaxWidth().height(0.5.dp).background(Hairline))
}

@Composable
private fun StepPill(symbol: String, onClick: () -> Unit) {
    Box(
        modifier = Modifier
            .size(width = 34.dp, height = 28.dp)
            .clip(RoundedCornerShape(4.dp))
            .background(DisplayBg)
            .border(1.dp, HairlineHi, RoundedCornerShape(4.dp))
            .clickable(onClick = onClick),
        contentAlignment = Alignment.Center
    ) {
        Text(symbol, color = InkMain, fontSize = 14.sp, fontWeight = FontWeight.Bold, fontFamily = FontFamily.Monospace)
    }
}

@Composable
private fun GamepadTab(
    useBle: Boolean,
    connected: Boolean,
    virtMask: Int,
    physMask: Int,
    onBit: (bit: Int, down: Boolean) -> Unit
) {
    // Gönderim kökte (physPadMask | virtMask); burada yalnızca sanal tuşlar ve gösterim
    val combined = virtMask or physMask

    fun setBit(bit: Int, down: Boolean) = onBit(bit, down)

    Column(
        modifier = Modifier.fillMaxSize(),
        verticalArrangement = Arrangement.SpaceBetween
    ) {
        // Üst durum bandı
        Column(
            modifier = Modifier
                .fillMaxWidth()
                .clip(RoundedCornerShape(6.dp))
                .background(PanelBg)
                .border(1.dp, Hairline, RoundedCornerShape(6.dp))
                .padding(12.dp),
            verticalArrangement = Arrangement.spacedBy(6.dp)
        ) {
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.SpaceBetween,
                verticalAlignment = Alignment.CenterVertically
            ) {
                Text(
                    "KABLOSUZ GAMEPAD (${if (useBle) "BLE" else "LAN"})",
                    color = CyanTrace,
                    fontSize = 10.sp,
                    fontWeight = FontWeight.Bold,
                    fontFamily = FontFamily.Monospace,
                    letterSpacing = 1.sp
                )
                Text(
                    if (connected) "AKTİF" else "BAĞLI DEĞİL",
                    color = if (connected) SignalGreen else FaultRed,
                    fontSize = 10.sp,
                    fontWeight = FontWeight.Bold,
                    fontFamily = FontFamily.Monospace
                )
            }
            Text(
                "DMT-99'u V + POWER ile Konsol modunda açın. Telefona bağlı Xbox / PS / USB kol da otomatik çalışır.",
                color = InkMuted,
                fontSize = 11.sp,
                fontFamily = FontFamily.Monospace
            )
            KeyValRow("AKTİF BİT MASKESİ", "0x" + combined.toString(16).uppercase(Locale.US).padStart(2, '0'))
        }

        // Orta alan: Sanal D-PAD + A/B butonları
        Column(
            modifier = Modifier
                .fillMaxWidth()
                .clip(RoundedCornerShape(8.dp))
                .background(DisplayBg)
                .border(1.dp, HairlineHi, RoundedCornerShape(8.dp))
                .padding(16.dp),
            verticalArrangement = Arrangement.spacedBy(20.dp)
        ) {
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.SpaceBetween,
                verticalAlignment = Alignment.CenterVertically
            ) {
                // D-PAD (3x3 ızgara)
                Column(
                    horizontalAlignment = Alignment.CenterHorizontally,
                    verticalArrangement = Arrangement.spacedBy(6.dp)
                ) {
                    PadHoldButton("▲", (combined and (1 shl 4)) != 0, CyanTrace, 56.dp, 52.dp) { setBit(1 shl 4, it) }
                    Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                        PadHoldButton("◄", (combined and (1 shl 6)) != 0, CyanTrace, 56.dp, 52.dp) { setBit(1 shl 6, it) }
                        Box(
                            modifier = Modifier
                                .size(56.dp, 52.dp)
                                .clip(RoundedCornerShape(6.dp))
                                .background(PanelBg)
                                .border(1.dp, Hairline, RoundedCornerShape(6.dp))
                        )
                        PadHoldButton("►", (combined and (1 shl 7)) != 0, CyanTrace, 56.dp, 52.dp) { setBit(1 shl 7, it) }
                    }
                    PadHoldButton("▼", (combined and (1 shl 5)) != 0, CyanTrace, 56.dp, 52.dp) { setBit(1 shl 5, it) }
                }

                // Sağ aksiyon butonları (B & A / ATEŞ)
                Column(
                    horizontalAlignment = Alignment.CenterHorizontally,
                    verticalArrangement = Arrangement.spacedBy(14.dp)
                ) {
                    PadHoldButton("A / ATEŞ", (combined and (1 shl 0)) != 0, SignalGreen, 118.dp, 64.dp) { setBit(1 shl 0, it) }
                    PadHoldButton("B", (combined and (1 shl 1)) != 0, AmberHold, 118.dp, 58.dp) { setBit(1 shl 1, it) }
                }
            }

            // Alt SELECT & START tuşları
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.spacedBy(12.dp)
            ) {
                Box(Modifier.weight(1f)) {
                    PadHoldButton("SELECT", (combined and (1 shl 2)) != 0, InkMuted, 160.dp, 46.dp, fillWidth = true) { setBit(1 shl 2, it) }
                }
                Box(Modifier.weight(1f)) {
                    PadHoldButton("START", (combined and (1 shl 3)) != 0, CyanTrace, 160.dp, 46.dp, fillWidth = true) { setBit(1 shl 3, it) }
                }
            }
        }

        // Alt not: VOLT-DOOM & NES eşleşmesi
        Text(
            "NES: D-PAD + A / B / START / SELECT   ·   VOLT-DOOM: D-PAD + ATEŞ",
            color = InkDim,
            fontSize = 10.sp,
            fontFamily = FontFamily.Monospace,
            modifier = Modifier.align(Alignment.CenterHorizontally)
        )
    }
}

@Composable
private fun PadHoldButton(
    label: String,
    pressed: Boolean,
    accent: Color,
    width: androidx.compose.ui.unit.Dp,
    height: androidx.compose.ui.unit.Dp,
    fillWidth: Boolean = false,
    onPressChanged: (Boolean) -> Unit
) {
    val mod = (if (fillWidth) Modifier.fillMaxWidth().height(height) else Modifier.size(width, height))
        .clip(RoundedCornerShape(8.dp))
        .background(if (pressed) accent.copy(alpha = 0.28f) else PanelBg)
        .border(if (pressed) 2.dp else 1.dp, if (pressed) accent else HairlineHi, RoundedCornerShape(8.dp))
        .pointerInput(Unit) {
            awaitEachGesture {
                awaitFirstDown(requireUnconsumed = false)
                onPressChanged(true)
                try {
                    waitForUpOrCancellation()
                } finally {
                    onPressChanged(false)
                }
            }
        }
    Box(modifier = mod, contentAlignment = Alignment.Center) {
        Text(
            label,
            color = if (pressed) accent else InkMain,
            fontSize = 13.sp,
            fontWeight = FontWeight.Bold,
            fontFamily = FontFamily.Monospace,
            maxLines = 1,
            softWrap = false
        )
    }
}

private data class ResBand(val name: String, val color: Color)
private data class ResistorInfo(
    val stdLabel: String,
    val diffPct: Double,
    val smdCode: String,
    val bands: List<ResBand>
)

private val RES_DIGIT_BANDS = arrayOf(
    ResBand("Siyah", Color(0xFF1A1A1A)),
    ResBand("Kahverengi", Color(0xFF7B3F00)),
    ResBand("Kırmızı", Color(0xFFD32F2F)),
    ResBand("Turuncu", Color(0xFFF57C00)),
    ResBand("Sarı", Color(0xFFFBC02D)),
    ResBand("Yeşil", Color(0xFF388E3C)),
    ResBand("Mavi", Color(0xFF1976D2)),
    ResBand("Mor", Color(0xFF7B1FA2)),
    ResBand("Gri", Color(0xFF757575)),
    ResBand("Beyaz", Color(0xFFF5F5F5))
)
private val RES_GOLD = ResBand("Altın", Color(0xFFD4AF37))
private val RES_SILVER = ResBand("Gümüş", Color(0xFFB0BEC5))
private val E24_BASE = intArrayOf(
    10, 11, 12, 13, 15, 16, 18, 20, 22, 24, 27, 30,
    33, 36, 39, 43, 47, 51, 56, 62, 68, 75, 82, 91
)

private fun computeResistorInfo(r: MeterReading): ResistorInfo? {
    if (r.mode != 5 || r.st != 1) return null
    val v = r.numericValue ?: return null
    val ohms = when (r.unit) {
        6 -> v
        7 -> v * 1_000.0
        8 -> v * 1_000_000.0
        else -> return null
    }
    if (ohms < 0.8 || ohms > 12_000_000.0) return null

    var bestVal = 10.0
    var bestErr = Double.MAX_VALUE
    var bestD1 = 1
    var bestD2 = 0
    var bestMul = 0
    for (exp in -1..5) {
        val mul = Math.pow(10.0, exp.toDouble())
        for (b in E24_BASE) {
            val cand = b * mul
            val err = kotlin.math.abs(ohms - cand) / cand
            if (err < bestErr) {
                bestErr = err
                bestVal = cand
                bestD1 = b / 10
                bestD2 = b % 10
                bestMul = exp
            }
        }
    }
    val diffPct = ((ohms - bestVal) / bestVal) * 100.0
    val mulBand = when (bestMul) {
        -2 -> RES_SILVER
        -1 -> RES_GOLD
        in 0..9 -> RES_DIGIT_BANDS[bestMul]
        else -> RES_DIGIT_BANDS[0]
    }
    val stdLabel = when {
        bestVal >= 1_000_000.0 -> {
            val m = bestVal / 1_000_000.0
            if (m == m.toLong().toDouble()) "${m.toLong()} MΩ" else String.format(Locale.US, "%.1f MΩ", m)
        }
        bestVal >= 1_000.0 -> {
            val k = bestVal / 1_000.0
            if (k == k.toLong().toDouble()) "${k.toLong()} kΩ" else String.format(Locale.US, "%.1f kΩ", k)
        }
        bestVal < 10.0 -> String.format(Locale.US, "%.1f Ω", bestVal)
        else -> "${bestVal.toLong()} Ω"
    }
    val smdCode = if (bestMul < 0) "${bestD1}R${bestD2}" else "$bestD1$bestD2$bestMul"
    return ResistorInfo(
        stdLabel = stdLabel,
        diffPct = diffPct,
        smdCode = smdCode,
        bands = listOf(RES_DIGIT_BANDS[bestD1], RES_DIGIT_BANDS[bestD2], mulBand, RES_GOLD)
    )
}

@Composable
private fun ResistorCodeCard(info: ResistorInfo) {
    val diffStr = String.format(Locale.US, "%+.1f%%", info.diffPct)
    val diffCol = if (kotlin.math.abs(info.diffPct) <= 5.0) SignalGreen else AmberHold
    Column(
        modifier = Modifier
            .fillMaxWidth()
            .clip(RoundedCornerShape(6.dp))
            .background(PanelBg)
            .border(1.dp, HairlineHi, RoundedCornerShape(6.dp))
            .padding(horizontal = 12.dp, vertical = 9.dp),
        verticalArrangement = Arrangement.spacedBy(7.dp)
    ) {
        Row(
            modifier = Modifier.fillMaxWidth(),
            horizontalArrangement = Arrangement.SpaceBetween,
            verticalAlignment = Alignment.CenterVertically
        ) {
            Row(horizontalArrangement = Arrangement.spacedBy(8.dp), verticalAlignment = Alignment.CenterVertically) {
                Text("E24 ${info.stdLabel}", color = CyanTrace, fontSize = 12.sp, fontWeight = FontWeight.Bold, fontFamily = FontFamily.Monospace)
                Text(diffStr, color = diffCol, fontSize = 11.sp, fontWeight = FontWeight.Bold, fontFamily = FontFamily.Monospace)
            }
            Text("SMD ${info.smdCode} · ±5%", color = InkMuted, fontSize = 11.sp, fontFamily = FontFamily.Monospace)
        }
        // Vektör 4-Bant Direnç Gövdesi
        Canvas(modifier = Modifier.fillMaxWidth().height(26.dp)) {
            val w = size.width
            val h = size.height
            val bodyL = w * 0.14f
            val bodyR = w * 0.86f
            val bodyW = bodyR - bodyL
            // Metal bacaklar
            drawLine(Color(0xFF90A4AE), Offset(0f, h / 2f), Offset(bodyL, h / 2f), strokeWidth = 3.dp.toPx())
            drawLine(Color(0xFF90A4AE), Offset(bodyR, h / 2f), Offset(w, h / 2f), strokeWidth = 3.dp.toPx())
            // Direnç gövdesi (bej/krem)
            drawRoundRect(
                color = Color(0xFFD7C29E),
                topLeft = Offset(bodyL, 2f),
                size = Size(bodyW, h - 4f),
                cornerRadius = CornerRadius(6.dp.toPx(), 6.dp.toPx())
            )
            // 4 Renk Bandı
            val xs = floatArrayOf(0.16f, 0.34f, 0.52f, 0.78f)
            val bw = bodyW * 0.085f
            info.bands.forEachIndexed { idx, band ->
                drawRect(
                    color = band.color,
                    topLeft = Offset(bodyL + bodyW * xs[idx], 2f),
                    size = Size(bw, h - 4f)
                )
            }
            drawRoundRect(
                color = Color(0xFF5D4037),
                topLeft = Offset(bodyL, 2f),
                size = Size(bodyW, h - 4f),
                cornerRadius = CornerRadius(6.dp.toPx(), 6.dp.toPx()),
                style = Stroke(width = 1.dp.toPx())
            )
        }
        Row(
            modifier = Modifier.fillMaxWidth(),
            horizontalArrangement = Arrangement.SpaceBetween
        ) {
            info.bands.forEach { b ->
                Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(4.dp)) {
                    Box(
                        modifier = Modifier
                            .size(9.dp)
                            .clip(RoundedCornerShape(2.dp))
                            .background(b.color)
                            .border(0.5.dp, HairlineHi, RoundedCornerShape(2.dp))
                    )
                    Text(b.name, color = InkMain, fontSize = 10.sp, fontFamily = FontFamily.Monospace)
                }
            }
        }
    }
}
