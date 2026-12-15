@file:OptIn(androidx.compose.material3.ExperimentalMaterial3Api::class)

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
import androidx.compose.foundation.BorderStroke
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
import androidx.compose.ui.unit.Dp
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
            OpenDmt99App(physPadMask = physPadMask.intValue)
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
    var savedStyle by remember { mutableIntStateOf(prefs.getInt("style", 1)) }
    var colorSrc by remember { mutableStateOf(prefs.getString("color_src", "device") ?: "device") }
    // Stil telefonda saklanır; cihazdan gelen değer onNewReading'de buraya eşitlenir
    val material = savedStyle == 1
    val scheme = remember(material, colorSrc, reading.themeIdx) {
        dmtColorScheme(material, colorSrc == "wall" && Build.VERSION.SDK_INT >= 31, reading.themeIdx, context)
    }
    val p = if (material) materialPalette(scheme) else classicPalette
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
        if (r.hasCfg && r.styleIdx != savedStyle) {
            savedStyle = r.styleIdx
            prefs.edit().putInt("style", r.styleIdx).apply()
        }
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
    DmtTheme(scheme = scheme, palette = p, material = material) {
        if (consoleOpen) {
            Column(
                modifier = Modifier
                    .fillMaxSize()
                    .background(p.chassis)
                    .statusBarsPadding()
                    .navigationBarsPadding()
                    .padding(12.dp),
                verticalArrangement = Arrangement.spacedBy(10.dp)
            ) {
                TechButton("◄ GERİ", p.accent, modifier = Modifier.fillMaxWidth()) { closeConsole() }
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
        } else {
        Column(
            modifier = Modifier
                .fillMaxSize()
                .background(p.chassis)
                .statusBarsPadding()
                .navigationBarsPadding()
        ) {
            val statusTitle: @Composable () -> Unit = {
                Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    Box(
                        modifier = Modifier
                            .size(8.dp)
                            .clip(CircleShape)
                            .background(if (connected) p.ok else p.inkDim)
                    )
                    Column {
                        Text(
                            "OPEN-DMT99",
                            color = p.ink,
                            fontSize = 14.sp,
                            fontWeight = FontWeight.Bold,
                            fontFamily = dmtMono(),
                            letterSpacing = 1.5.sp
                        )
                        Text(
                            connLabel,
                            color = if (connected) p.accent else p.inkMuted,
                            fontSize = 10.sp,
                            fontFamily = dmtMono()
                        )
                    }
                }
            }
            val statusActions: @Composable () -> Unit = {
                Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                    // Hızlı BLE / LAN geçişi
                    Row(
                        modifier = Modifier
                            .clip(RoundedCornerShape(4.dp))
                            .background(p.display)
                            .border(1.dp, p.hairline, RoundedCornerShape(4.dp))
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
            if (material) {
                TopAppBar(
                    title = statusTitle,
                    actions = { statusActions() },
                    colors = TopAppBarDefaults.topAppBarColors(containerColor = p.panel),
                    windowInsets = WindowInsets(0, 0, 0, 0)
                )
            } else {
                Row(
                    modifier = Modifier
                        .fillMaxWidth()
                        .background(p.panel)
                        .padding(horizontal = 14.dp, vertical = 10.dp),
                    verticalAlignment = Alignment.CenterVertically,
                    horizontalArrangement = Arrangement.SpaceBetween
                ) {
                    statusTitle()
                    statusActions()
                }
            }
            Box(Modifier.fillMaxWidth().height(1.dp).background(p.hairline))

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
                        },
                        style = savedStyle,
                        onStyle = {
                            savedStyle = it
                            prefs.edit().putInt("style", it).apply()
                        },
                        colorSrc = colorSrc,
                        onColorSrc = {
                            colorSrc = it
                            prefs.edit().putString("color_src", it).apply()
                        }
                    )
                }
            }

            // Alt Teknik Sekme Çubuğu (Özel Vektör İkonlar, Sıfır Emoji)
            val labels = listOf("ÖLÇÜM", "EKRAN", "KAYIT", "CİHAZ")
            if (material) {
                NavigationBar(containerColor = p.panel, windowInsets = WindowInsets(0, 0, 0, 0)) {
                    labels.forEachIndexed { idx, label ->
                        NavigationBarItem(
                            selected = tab == idx,
                            onClick = { tab = idx },
                            icon = { TabVectorIcon(idx, if (tab == idx) p.accent else p.inkMuted) },
                            label = { Text(label, fontSize = 10.sp, letterSpacing = 0.8.sp) },
                            colors = NavigationBarItemDefaults.colors(indicatorColor = p.accent.copy(alpha = 0.18f))
                        )
                    }
                }
            } else {
                Row(
                    modifier = Modifier
                        .fillMaxWidth()
                        .background(p.panel)
                        .height(58.dp),
                    verticalAlignment = Alignment.CenterVertically
                ) {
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
                                    .background(if (active) p.accent else Color.Transparent)
                            )
                            Spacer(Modifier.weight(1f))
                            TabVectorIcon(idx, if (active) p.accent else p.inkMuted)
                            Spacer(Modifier.height(4.dp))
                            Text(
                                label,
                                color = if (active) p.ink else p.inkMuted,
                                fontSize = 10.sp,
                                fontWeight = if (active) FontWeight.Bold else FontWeight.Medium,
                                fontFamily = dmtMono(),
                                letterSpacing = 0.8.sp
                            )
                            Spacer(Modifier.weight(1f))
                        }
                    }
                }
            }
        }
        }
    }
}

// Klasik: çizgili köşeli panel; Material: Card. Sıra ve ölçüler iki stilde aynı.
@Composable
private fun DmtPanel(
    modifier: Modifier,
    bg: Color,
    edge: Color,
    pad: PaddingValues,
    spacing: Dp = 0.dp,
    radius: Dp = 6.dp,
    content: @Composable ColumnScope.() -> Unit
) {
    if (LocalMaterialStyle.current) {
        Card(
            modifier = modifier,
            shape = RoundedCornerShape(radius),
            colors = CardDefaults.cardColors(containerColor = bg)
        ) {
            Column(modifier = Modifier.padding(pad), verticalArrangement = Arrangement.spacedBy(spacing), content = content)
        }
    } else {
        Column(
            modifier = modifier
                .clip(RoundedCornerShape(radius))
                .background(bg)
                .border(1.dp, edge, RoundedCornerShape(radius))
                .padding(pad),
            verticalArrangement = Arrangement.spacedBy(spacing),
            content = content
        )
    }
}

// Veri tablosu başlığı: Klasik monospace, Material tipografi ölçeği
@Composable
private fun DmtStatStrip(min: String, avg: String, max: String) {
    val p = LocalDmtPalette.current
    val cells: @Composable RowScope.() -> Unit = {
        StatCell("MIN", min, Modifier.weight(1f))
        Box(Modifier.fillMaxHeight().width(1.dp).background(p.hairline))
        StatCell("AVG", avg, Modifier.weight(1f))
        Box(Modifier.fillMaxHeight().width(1.dp).background(p.hairline))
        StatCell("MAX", max, Modifier.weight(1f))
    }
    if (LocalMaterialStyle.current) {
        Card(modifier = Modifier.fillMaxWidth(), colors = CardDefaults.cardColors(containerColor = p.panel)) {
            Row(modifier = Modifier.fillMaxWidth().height(IntrinsicSize.Min), content = cells)
        }
    } else {
        Row(
            modifier = Modifier
                .fillMaxWidth()
                .clip(RoundedCornerShape(6.dp))
                .background(p.panel)
                .border(1.dp, p.hairline, RoundedCornerShape(6.dp))
                .height(IntrinsicSize.Min),
            content = cells
        )
    }
}

@Composable
private fun DmtCaption(text: String) {
    val p = LocalDmtPalette.current
    if (LocalMaterialStyle.current) {
        Text(text, color = p.inkMuted, style = MaterialTheme.typography.labelMedium)
    } else {
        Text(text, color = p.inkMuted, fontSize = 10.sp, fontFamily = FontFamily.Monospace)
    }
}

@Composable
private fun ModeChip(text: String, active: Boolean, onClick: () -> Unit) {
    val p = LocalDmtPalette.current
    if (LocalMaterialStyle.current) {
        FilterChip(
            selected = active,
            onClick = onClick,
            label = { Text(text, fontSize = 11.sp, fontWeight = FontWeight.Bold) },
            colors = FilterChipDefaults.filterChipColors(
                selectedContainerColor = p.accent.copy(alpha = 0.18f),
                selectedLabelColor = p.accent
            )
        )
        return
    }
    Box(
        modifier = Modifier
            .background(if (active) p.accent.copy(alpha = 0.18f) else Color.Transparent)
            .clickable(onClick = onClick)
            .padding(horizontal = 9.dp, vertical = 4.dp)
    ) {
        Text(
            text,
            color = if (active) p.accent else p.inkMuted,
            fontSize = 10.sp,
            fontWeight = FontWeight.Bold,
            fontFamily = dmtMono()
        )
    }
}

@Composable
private fun BatteryIndicator(pct: Int) {
    val p = LocalDmtPalette.current
    val clamped = pct.coerceIn(0, 100)
    val col = when {
        clamped <= 15 -> p.fault
        clamped <= 30 -> p.hold
        else -> p.ok
    }
    Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(5.dp)) {
        Canvas(modifier = Modifier.size(22.dp, 11.dp)) {
            drawRoundRect(
                color = p.inkMuted,
                topLeft = Offset(0f, 0f),
                size = Size(size.width - 3f, size.height),
                cornerRadius = CornerRadius(2f, 2f),
                style = Stroke(width = 1.5f)
            )
            drawRect(color = p.inkMuted, topLeft = Offset(size.width - 2.5f, size.height * 0.28f), size = Size(2.5f, size.height * 0.44f))
            val fillW = ((size.width - 7f) * clamped / 100f).coerceAtLeast(0f)
            if (fillW > 0f) {
                drawRect(color = col, topLeft = Offset(2f, 2f), size = Size(fillW, size.height - 4f))
            }
        }
        Text("$clamped%", color = p.ink, fontSize = 11.sp, fontFamily = dmtMono())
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
    val p = LocalDmtPalette.current
    val danger = reading.isHv || reading.isShort
    val measurer = rememberTextMeasurer()
    val density = LocalDensity.current
    val valueStyle = TextStyle(
        fontSize = 100.sp,
        fontWeight = FontWeight.Bold,
        fontFamily = dmtMono(),
        fontFeatureSettings = "tnum"
    )
    val value = reading.formattedValue
    val status = when {
        reading.isShort -> "KISA DEVRE" to p.fault
        reading.st == 2 -> "AŞIM" to p.fault
        reading.st == 3 -> "ÖLÇÜYOR" to p.accent
        reading.st == 1 -> "TAMAM" to p.ok
        else -> "BEKLİYOR" to p.inkMuted
    }

    DmtPanel(
        modifier = Modifier.fillMaxSize(),
        bg = p.display,
        edge = if (danger) p.fault else p.hairlineHi,
        pad = PaddingValues(14.dp),
        spacing = 8.dp
    ) {
        Row(
            modifier = Modifier.fillMaxWidth(),
            horizontalArrangement = Arrangement.SpaceBetween,
            verticalAlignment = Alignment.CenterVertically
        ) {
            Text(
                reading.modeName.uppercase(Locale.US),
                color = p.accent,
                fontSize = 13.sp,
                fontWeight = FontWeight.Bold,
                fontFamily = dmtMono(),
                letterSpacing = 1.sp
            )
            Text(
                status.first,
                color = status.second,
                fontSize = 12.sp,
                fontWeight = FontWeight.Bold,
                fontFamily = dmtMono()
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
                color = if (danger) p.fault else p.ink,
                style = valueStyle.copy(fontSize = minOf(fitW, fitH).coerceAtLeast(1f).sp),
                maxLines = 1,
                softWrap = false
            )
        }

        Text(
            reading.unitStr,
            color = if (danger) p.fault else p.accent,
            fontSize = 26.sp,
            fontWeight = FontWeight.Bold,
            fontFamily = dmtMono(),
            modifier = Modifier.fillMaxWidth(),
            textAlign = androidx.compose.ui.text.style.TextAlign.End
        )

        Box(Modifier.fillMaxWidth().height(1.dp).background(p.hairline))
        Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
            Annunciator("HV!", reading.isHv, p.fault)
            Annunciator("HOLD", reading.isHold, p.hold)
            Annunciator("REL", reading.isRel, p.ok)
            Annunciator("OTO-TUT", reading.isAutoHold, p.accent)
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
    val p = LocalDmtPalette.current
    val danger = reading.isHv || reading.isShort
    Column(verticalArrangement = Arrangement.spacedBy(10.dp), modifier = Modifier.fillMaxSize()) {
        // Gömülü OLED Ölçüm Paneli
        DmtPanel(
            modifier = Modifier.fillMaxWidth(),
            bg = p.display,
            edge = if (danger) p.fault else p.hairlineHi,
            pad = PaddingValues(14.dp)
        ) {
            Row(modifier = Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceBetween, verticalAlignment = Alignment.CenterVertically) {
                Text(
                    reading.modeName.uppercase(Locale.US),
                    color = p.accent,
                    fontSize = 12.sp,
                    fontWeight = FontWeight.Bold,
                    fontFamily = dmtMono(),
                    letterSpacing = 1.sp
                )
                Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                    Annunciator("HOLD", reading.isHold, p.hold)
                    Annunciator("REL", reading.isRel, p.ok)
                    Annunciator("HV!", reading.isHv, p.fault)
                    if (reading.isShort) Annunciator("SHORT", true, p.fault)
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
                    color = if (danger) p.fault else p.ink,
                    fontSize = 60.sp,
                    fontWeight = FontWeight.Bold,
                    fontFamily = dmtMono(),
                    style = TextStyle(fontFeatureSettings = "tnum"),
                    maxLines = 1
                )
                Spacer(Modifier.width(8.dp))
                Text(
                    text = reading.unitStr,
                    color = if (danger) p.fault else p.accent,
                    fontSize = 22.sp,
                    fontWeight = FontWeight.Bold,
                    fontFamily = dmtMono(),
                    modifier = Modifier.padding(bottom = 10.dp)
                )
            }

            Spacer(Modifier.height(10.dp))
            Box(Modifier.fillMaxWidth().height(1.dp).background(p.hairline))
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
                Text("PK-PK $pkpk", color = p.inkMuted, fontSize = 11.sp, fontFamily = dmtMono())
                Text("RX #${reading.rxCount}", color = p.inkMuted, fontSize = 11.sp, fontFamily = dmtMono())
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
        DmtStatStrip(
            min = statMin?.let { String.format(Locale.US, "%.3f", it) } ?: "---",
            avg = statAvg?.let { String.format(Locale.US, "%.3f", it) } ?: "---",
            max = statMax?.let { String.format(Locale.US, "%.3f", it) } ?: "---"
        )

        // Osiloskop Tarzı Canlı Trend Grafiği
        DmtPanel(
            modifier = Modifier.fillMaxWidth().weight(1f),
            bg = p.display,
            edge = p.hairline,
            pad = PaddingValues(10.dp)
        ) {
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.SpaceBetween,
                verticalAlignment = Alignment.CenterVertically
            ) {
                Text(
                    "TREND · ${history.size}/120",
                    color = p.inkMuted,
                    fontSize = 10.sp,
                    fontFamily = dmtMono(),
                    letterSpacing = 1.sp
                )
                Text(
                    "SIFIRLA",
                    color = p.accent,
                    fontSize = 10.sp,
                    fontWeight = FontWeight.Bold,
                    fontFamily = dmtMono(),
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
                        drawLine(p.hairline, Offset(0f, y), Offset(w, y), 1f, pathEffect = dash)
                    }
                    for (i in 1..7) {
                        val x = w * i / 8f
                        drawLine(p.hairline, Offset(x, 0f), Offset(x, h), 1f, pathEffect = dash)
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
                            brush = Brush.verticalGradient(listOf(p.accent.copy(alpha = 0.22f), Color.Transparent))
                        )
                        drawPath(linePath, p.accent, style = Stroke(width = 2.dp.toPx(), join = StrokeJoin.Round))
                    }
                }
                if (maxV != null && minV != null) {
                    Text(
                        String.format(Locale.US, "%.2f", maxV),
                        color = p.inkMuted,
                        fontSize = 9.sp,
                        fontFamily = dmtMono(),
                        modifier = Modifier.align(Alignment.TopStart)
                    )
                    Text(
                        String.format(Locale.US, "%.2f", minV),
                        color = p.inkMuted,
                        fontSize = 9.sp,
                        fontFamily = dmtMono(),
                        modifier = Modifier.align(Alignment.BottomStart)
                    )
                }
            }
        }
    }
}

@Composable
private fun Annunciator(text: String, active: Boolean, activeColor: Color) {
    val p = LocalDmtPalette.current
    if (LocalMaterialStyle.current) {
        SuggestionChip(
            onClick = {},
            label = { Text(text, fontSize = 10.sp, fontWeight = FontWeight.Bold) },
            colors = SuggestionChipDefaults.suggestionChipColors(
                containerColor = if (active) activeColor.copy(alpha = 0.2f) else Color.Transparent,
                labelColor = if (active) activeColor else p.inkDim
            ),
            border = SuggestionChipDefaults.suggestionChipBorder(
                enabled = true,
                borderColor = if (active) activeColor else p.inkDim
            )
        )
        return
    }
    Box(
        modifier = Modifier
            .clip(RoundedCornerShape(3.dp))
            .background(if (active) activeColor.copy(alpha = 0.2f) else Color.Transparent)
            .border(1.dp, if (active) activeColor else p.inkDim, RoundedCornerShape(3.dp))
            .padding(horizontal = 5.dp, vertical = 1.dp)
    ) {
        Text(
            text,
            color = if (active) activeColor else p.inkDim,
            fontSize = 9.sp,
            fontWeight = FontWeight.Bold,
            fontFamily = dmtMono()
        )
    }
}

@Composable
private fun StatCell(label: String, value: String, modifier: Modifier) {
    val p = LocalDmtPalette.current
    if (LocalMaterialStyle.current) {
        Column(modifier = modifier.padding(vertical = 8.dp, horizontal = 6.dp), horizontalAlignment = Alignment.CenterHorizontally) {
            Text(label, color = p.inkMuted, style = MaterialTheme.typography.labelSmall)
            Text(value, color = p.ink, style = MaterialTheme.typography.titleMedium)
        }
        return
    }
    Column(
        modifier = modifier.padding(vertical = 8.dp, horizontal = 6.dp),
        horizontalAlignment = Alignment.CenterHorizontally
    ) {
        Text(label, color = p.inkMuted, fontSize = 9.sp, fontFamily = dmtMono(), letterSpacing = 1.sp)
        Spacer(Modifier.height(2.dp))
        Text(value, color = p.ink, fontSize = 14.sp, fontWeight = FontWeight.SemiBold, fontFamily = dmtMono())
    }
}

@Composable
private fun TechButton(
    text: String,
    accent: Color = LocalDmtPalette.current.accent,
    filled: Boolean = false,
    enabled: Boolean = true,
    modifier: Modifier = Modifier,
    onClick: () -> Unit
) {
    val p = LocalDmtPalette.current
    if (LocalMaterialStyle.current) {
        FilledTonalButton(
            onClick = onClick,
            enabled = enabled,
            modifier = modifier,
            colors = ButtonDefaults.filledTonalButtonColors(
                containerColor = if (filled) accent.copy(alpha = 0.2f) else p.panel,
                contentColor = if (filled) accent else p.ink,
                disabledContainerColor = p.panel,
                disabledContentColor = p.inkDim
            )
        ) {
            Text(text, fontSize = 12.sp, fontWeight = FontWeight.SemiBold, maxLines = 1, softWrap = false, overflow = TextOverflow.Ellipsis)
        }
        return
    }
    val borderCol = if (enabled) accent else p.inkDim
    val bgCol = if (filled && enabled) accent.copy(alpha = 0.2f) else p.panel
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
            color = if (enabled) (if (filled) accent else p.ink) else p.inkDim,
            fontSize = 11.sp,
            fontWeight = FontWeight.Bold,
            fontFamily = dmtMono(),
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
    val p = LocalDmtPalette.current
    val showingHw = hwBitmap != null
    val liveBmp = remember(reading, statMin, statAvg, statMax) {
        renderVirtualScreenBitmap(reading, statMin, statAvg, statMax)
    }
    Column(verticalArrangement = Arrangement.spacedBy(10.dp), modifier = Modifier.fillMaxSize()) {
        Row(horizontalArrangement = Arrangement.spacedBy(8.dp), modifier = Modifier.fillMaxWidth()) {
            TechButton(
                text = "PNG PAYLAŞ (0 ms)",
                accent = p.ok,
                filled = true,
                modifier = Modifier.weight(1f),
                onClick = { onShare(showingHw) }
            )
            TechButton(
                text = if (busy) "ÇEKİLİYOR..." else "DONANIM SS",
                accent = p.accent,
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
                color = p.inkMuted,
                fontSize = 11.sp,
                fontFamily = dmtMono()
            )
            if (showingHw) {
                Text(
                    "CANLIYA DÖN",
                    color = p.accent,
                    fontSize = 10.sp,
                    fontWeight = FontWeight.Bold,
                    fontFamily = dmtMono(),
                    modifier = Modifier.clickable(onClick = onClearHw).padding(4.dp)
                )
            }
        }
        val shot: @Composable () -> Unit = {
            Image(
                bitmap = (hwBitmap ?: liveBmp).asImageBitmap(),
                contentDescription = "DMT-99 Ekran",
                modifier = Modifier.fillMaxSize()
            )
        }
        if (LocalMaterialStyle.current) {
            Card(
                modifier = Modifier.fillMaxWidth().aspectRatio(320f / 240f),
                colors = CardDefaults.cardColors(containerColor = p.display)
            ) { shot() }
        } else {
            Box(
                modifier = Modifier
                    .fillMaxWidth()
                    .aspectRatio(320f / 240f)
                    .clip(RoundedCornerShape(6.dp))
                    .background(p.display)
                    .border(1.dp, p.hairlineHi, RoundedCornerShape(6.dp)),
                contentAlignment = Alignment.Center
            ) { shot() }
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
    val p = LocalDmtPalette.current
    val fmt = remember { SimpleDateFormat("HH:mm:ss.S", Locale.US) }
    Column(verticalArrangement = Arrangement.spacedBy(10.dp), modifier = Modifier.fillMaxSize()) {
        Row(horizontalArrangement = Arrangement.spacedBy(8.dp), modifier = Modifier.fillMaxWidth()) {
            TechButton(
                text = if (recording) "DURDUR (${logs.size})" else "KAYIT BAŞLAT",
                accent = if (recording) p.fault else p.ok,
                filled = true,
                modifier = Modifier.weight(1f),
                onClick = onToggle
            )
            TechButton("CSV", p.accent, enabled = logs.isNotEmpty(), onClick = onExportCsv)
            TechButton("SİL", p.inkMuted, enabled = logs.isNotEmpty(), onClick = onClear)
        }
        DmtPanel(
            modifier = Modifier.fillMaxSize(),
            bg = p.display,
            edge = p.hairline,
            pad = PaddingValues(0.dp)
        ) {
            Row(
                modifier = Modifier.fillMaxWidth().background(p.panel).padding(horizontal = 10.dp, vertical = 6.dp),
                horizontalArrangement = Arrangement.SpaceBetween
            ) {
                DmtCaption("ZAMAN")
                DmtCaption("MOD")
                DmtCaption("DEĞER")
            }
            Box(Modifier.fillMaxWidth().height(1.dp).background(p.hairline))
            LazyColumn(modifier = Modifier.fillMaxSize().padding(horizontal = 10.dp)) {
                items(logs.take(300)) { e ->
                    Row(
                        modifier = Modifier.fillMaxWidth().padding(vertical = 5.dp),
                        horizontalArrangement = Arrangement.SpaceBetween
                    ) {
                        Text(fmt.format(Date(e.timestampMs)), color = p.inkMuted, fontSize = 11.sp, fontFamily = dmtMono())
                        Text(e.mode, color = p.accent, fontSize = 11.sp, fontFamily = dmtMono())
                        Text("${e.formatted} ${e.unit}", color = p.ink, fontSize = 12.sp, fontFamily = dmtMono())
                    }
                    Box(Modifier.fillMaxWidth().height(0.5.dp).background(p.hairline))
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
    onPickOta: (String) -> Unit,
    style: Int,
    onStyle: (Int) -> Unit,
    colorSrc: String,
    onColorSrc: (String) -> Unit
) {
    val p = LocalDmtPalette.current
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
        DmtPanel(
            modifier = Modifier.fillMaxWidth(),
            bg = p.panel,
            edge = p.hairline,
            pad = PaddingValues(12.dp),
            spacing = 8.dp
        ) {
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.SpaceBetween,
                verticalAlignment = Alignment.CenterVertically
            ) {
                Text(
                    "ÖLÇÜM MODU (${if (useBle) "BLE" else "LAN"})",
                    color = p.accent,
                    fontSize = 10.sp,
                    fontWeight = FontWeight.Bold,
                    fontFamily = dmtMono(),
                    letterSpacing = 1.sp
                )
                Text(
                    reading.modeName.uppercase(Locale.US),
                    color = p.ok,
                    fontSize = 10.sp,
                    fontWeight = FontWeight.Bold,
                    fontFamily = dmtMono()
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
                            accent = if (active) p.accent else p.inkMuted,
                            filled = active,
                            modifier = Modifier.weight(1f)
                        ) { onSendCtrl(1, wireId) }
                    }
                }
            }
            Box(Modifier.fillMaxWidth().height(1.dp).background(p.hairline))
            Row(horizontalArrangement = Arrangement.spacedBy(6.dp), modifier = Modifier.fillMaxWidth()) {
                TechButton(
                    text = if (reading.isHold) "HOLD: AÇIK" else "HOLD",
                    accent = if (reading.isHold) p.hold else p.inkMuted,
                    filled = reading.isHold,
                    modifier = Modifier.weight(1f)
                ) { onSendCtrl(6, 1) }
                TechButton(
                    text = if (reading.isAutoHold) "OTO-TUT: AÇIK" else "OTO-TUT",
                    accent = if (reading.isAutoHold) p.accent else p.inkMuted,
                    filled = reading.isAutoHold,
                    modifier = Modifier.weight(1f)
                ) { onSendCtrl(6, 3) }
                TechButton(
                    text = if (reading.isRel) "REL: AÇIK" else "REL",
                    accent = if (reading.isRel) p.ok else p.inkMuted,
                    filled = reading.isRel,
                    modifier = Modifier.weight(1f)
                ) { onSendCtrl(6, 2) }
            }
        }

        // 2. Multimetre Ayarları (DMT-99 iç menüsüyle birebir tutarlı, canlı senkronize liste)
        DmtPanel(
            modifier = Modifier.fillMaxWidth(),
            bg = p.panel,
            edge = p.hairline,
            pad = PaddingValues(horizontal = 12.dp, vertical = 10.dp)
        ) {
            Row(
                modifier = Modifier.fillMaxWidth().padding(bottom = 8.dp),
                horizontalArrangement = Arrangement.SpaceBetween,
                verticalAlignment = Alignment.CenterVertically
            ) {
                Text(
                    "MULTİMETRE AYARLARI",
                    color = p.accent,
                    fontSize = 10.sp,
                    fontWeight = FontWeight.Bold,
                    fontFamily = dmtMono(),
                    letterSpacing = 1.sp
                )
                Text(
                    if (reading.hasCfg) "SENKRONİZE" else "BEKLENİYOR",
                    color = if (reading.hasCfg) p.ok else p.inkDim,
                    fontSize = 9.sp,
                    fontFamily = dmtMono()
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
                Text("Parlaklık", color = p.ink, fontSize = 13.sp, fontFamily = dmtMono())
                Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    StepPill("-") {
                        val next = (reading.brightnessPct - 10).coerceAtLeast(10)
                        onSendCtrl(3, next)
                    }
                    Text(
                        "%${reading.brightnessPct}",
                        color = p.accent,
                        fontSize = 12.sp,
                        fontWeight = FontWeight.Bold,
                        fontFamily = dmtMono(),
                        modifier = Modifier.width(42.dp),
                        textAlign = androidx.compose.ui.text.style.TextAlign.Center
                    )
                    StepPill("+") {
                        val next = (reading.brightnessPct + 10).coerceAtMost(100)
                        onSendCtrl(3, next)
                    }
                }
            }
            Box(Modifier.fillMaxWidth().height(0.5.dp).background(p.hairline))
            Row(
                modifier = Modifier.fillMaxWidth().padding(vertical = 8.dp),
                horizontalArrangement = Arrangement.SpaceBetween,
                verticalAlignment = Alignment.CenterVertically
            ) {
                Text("Oto-Tut süresi", color = p.ink, fontSize = 13.sp, fontFamily = dmtMono())
                Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    StepPill("-") { onSendCtrl(14, (reading.autoHoldSec - 1).coerceAtLeast(1)) }
                    Text(
                        "${reading.autoHoldSec} sn",
                        color = p.accent,
                        fontSize = 12.sp,
                        fontWeight = FontWeight.Bold,
                        fontFamily = dmtMono(),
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
            SettingValueRow("Stil", styleNames[style.coerceIn(0, 1)]) {
                onStyle(1 - style)
                onSendCtrl(15, 1 - style) // bağlı değilse gönderim düşer, bağlanınca cihazın değeri gelir
            }
            if (Build.VERSION.SDK_INT >= 31 && LocalMaterialStyle.current) {
                SettingValueRow("Renk kaynağı", if (colorSrc == "wall") "Duvar kâğıdı" else "Cihaz teması") {
                    onColorSrc(if (colorSrc == "wall") "device" else "wall")
                }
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
        DmtPanel(
            modifier = Modifier.fillMaxWidth(),
            bg = p.panel,
            edge = p.hairline,
            pad = PaddingValues(12.dp),
            spacing = 8.dp
        ) {
            Text("WI-FI KURULUMU (BLE → ESP32 FLASH)", color = p.inkMuted, fontSize = 10.sp, fontFamily = dmtMono(), letterSpacing = 1.sp)
            TechTextField(provSsid, { provSsid = it }, "Wi-Fi Ağ Adı (SSID)")
            TechTextField(provPass, { provPass = it }, "Wi-Fi Şifresi")
            TechButton("ESP32'YE KAYDET VE BAĞLAN (BLE)", p.ok, filled = true, enabled = provSsid.isNotBlank(), modifier = Modifier.fillMaxWidth()) {
                onProvisionWifi(provSsid, provPass)
            }
        }

        // 3. LAN & Cihaz Durumu
        DmtPanel(
            modifier = Modifier.fillMaxWidth(),
            bg = p.panel,
            edge = p.hairline,
            pad = PaddingValues(12.dp),
            spacing = 8.dp
        ) {
            Text("LAN ADRESİ", color = p.inkMuted, fontSize = 10.sp, fontFamily = dmtMono(), letterSpacing = 1.sp)
            Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                Box(Modifier.weight(1f)) { TechTextField(wifiIp, onIpChange, "192.168.0.70") }
                TechButton("SORGULA", p.accent, onClick = onRefreshStatus)
            }
            KeyValRow("ESP32 FW", devVer)
            KeyValRow("OTA SLOT", devSlot)
            KeyValRow("UPTIME", devUptime)
            KeyValRow("DMT-99 RX", devRx)
            KeyValRow("BLE GATT", "d9900001..03")
        }

        // 4. Kablosuz Firmware Güncelleme
        DmtPanel(
            modifier = Modifier.fillMaxWidth(),
            bg = p.panel,
            edge = p.hairline,
            pad = PaddingValues(12.dp),
            spacing = 10.dp
        ) {
            Text("KABLOSUZ FIRMWARE (OTA)", color = p.inkMuted, fontSize = 10.sp, fontFamily = dmtMono(), letterSpacing = 1.sp)
            Row(horizontalArrangement = Arrangement.spacedBy(8.dp), modifier = Modifier.fillMaxWidth()) {
                TechButton("DMT-99 .BIN", p.accent, filled = true, enabled = !otaBusy, modifier = Modifier.weight(1f)) {
                    onPickOta("/rvswd/flash")
                }
                TechButton("ESP32 .BIN", p.hold, enabled = !otaBusy, modifier = Modifier.weight(1f)) {
                    onPickOta("/ota/esp32")
                }
            }
            if (otaMsg.isNotEmpty()) {
                Text(otaMsg, color = p.ok, fontSize = 11.sp, fontFamily = dmtMono())
            }
        }
    }
}

@Composable
private fun TechTextField(value: String, onValueChange: (String) -> Unit, placeholder: String) {
    val p = LocalDmtPalette.current
    if (LocalMaterialStyle.current) {
        OutlinedTextField(
            value = value,
            onValueChange = onValueChange,
            singleLine = true,
            placeholder = { Text(placeholder) },
            modifier = Modifier.fillMaxWidth()
        )
        return
    }
    Box(
        modifier = Modifier
            .fillMaxWidth()
            .clip(RoundedCornerShape(4.dp))
            .background(p.display)
            .border(1.dp, p.hairlineHi, RoundedCornerShape(4.dp))
            .padding(horizontal = 10.dp, vertical = 10.dp)
    ) {
        if (value.isEmpty()) {
            Text(placeholder, color = p.inkDim, fontSize = 13.sp, fontFamily = dmtMono())
        }
        BasicTextField(
            value = value,
            onValueChange = onValueChange,
            singleLine = true,
            textStyle = TextStyle(color = p.ink, fontSize = 13.sp, fontFamily = dmtMono()),
            cursorBrush = SolidColor(p.accent),
            modifier = Modifier.fillMaxWidth()
        )
    }
}

@Composable
private fun KeyValRow(k: String, v: String) {
    val p = LocalDmtPalette.current
    if (LocalMaterialStyle.current) {
        ListItem(
            headlineContent = { Text(k) },
            trailingContent = { Text(v, fontWeight = FontWeight.Medium) },
            colors = ListItemDefaults.colors(containerColor = Color.Transparent)
        )
        return
    }
    Row(modifier = Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceBetween) {
        Text(k, color = p.inkMuted, fontSize = 11.sp, fontFamily = dmtMono())
        Text(v, color = p.ink, fontSize = 11.sp, fontWeight = FontWeight.Medium, fontFamily = dmtMono())
    }
}

@Composable
private fun SettingValueRow(label: String, value: String, showDivider: Boolean = true, onClick: () -> Unit) {
    val p = LocalDmtPalette.current
    if (LocalMaterialStyle.current) {
        ListItem(
            headlineContent = { Text(label) },
            trailingContent = { Text(value, color = p.accent, fontWeight = FontWeight.Bold, maxLines = 1) },
            modifier = Modifier.clickable(onClick = onClick),
            colors = ListItemDefaults.colors(containerColor = Color.Transparent)
        )
        if (showDivider) HorizontalDivider(color = p.hairline)
        return
    }
    Row(
        modifier = Modifier
            .fillMaxWidth()
            .clickable(onClick = onClick)
            .padding(vertical = 10.dp),
        horizontalArrangement = Arrangement.SpaceBetween,
        verticalAlignment = Alignment.CenterVertically
    ) {
        Text(label, color = p.ink, fontSize = 13.sp, fontFamily = dmtMono())
        Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(6.dp)) {
            Text(
                value,
                color = p.accent,
                fontSize = 12.sp,
                fontWeight = FontWeight.Bold,
                fontFamily = dmtMono(),
                maxLines = 1,
                softWrap = false
            )
            Text(">", color = p.inkDim, fontSize = 12.sp, fontFamily = dmtMono())
        }
    }
    if (showDivider) Box(Modifier.fillMaxWidth().height(0.5.dp).background(p.hairline))
}

@Composable
private fun SettingToggleRow(label: String, isOn: Boolean, showDivider: Boolean = true, onClick: () -> Unit) {
    val p = LocalDmtPalette.current
    if (LocalMaterialStyle.current) {
        ListItem(
            headlineContent = { Text(label) },
            trailingContent = { Switch(checked = isOn, onCheckedChange = null) },
            modifier = Modifier.clickable(onClick = onClick),
            colors = ListItemDefaults.colors(containerColor = Color.Transparent)
        )
        if (showDivider) HorizontalDivider(color = p.hairline)
        return
    }
    Row(
        modifier = Modifier
            .fillMaxWidth()
            .clickable(onClick = onClick)
            .padding(vertical = 9.dp),
        horizontalArrangement = Arrangement.SpaceBetween,
        verticalAlignment = Alignment.CenterVertically
    ) {
        Text(label, color = p.ink, fontSize = 13.sp, fontFamily = dmtMono())
        Row(
            modifier = Modifier
                .clip(RoundedCornerShape(4.dp))
                .background(if (isOn) p.ok.copy(alpha = 0.16f) else p.display)
                .border(1.dp, if (isOn) p.ok else p.hairlineHi, RoundedCornerShape(4.dp))
                .padding(horizontal = 10.dp, vertical = 4.dp),
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.spacedBy(6.dp)
        ) {
            Box(
                modifier = Modifier
                    .size(7.dp)
                    .clip(CircleShape)
                    .background(if (isOn) p.ok else p.inkDim)
            )
            Text(
                if (isOn) "AÇIK" else "KAPALI",
                color = if (isOn) p.ok else p.inkMuted,
                fontSize = 11.sp,
                fontWeight = FontWeight.Bold,
                fontFamily = dmtMono()
            )
        }
    }
    if (showDivider) Box(Modifier.fillMaxWidth().height(0.5.dp).background(p.hairline))
}

@Composable
private fun StepPill(symbol: String, onClick: () -> Unit) {
    val p = LocalDmtPalette.current
    if (LocalMaterialStyle.current) {
        FilledTonalButton(
            onClick = onClick,
            modifier = Modifier.size(width = 40.dp, height = 36.dp),
            contentPadding = PaddingValues(0.dp)
        ) {
            Text(symbol, fontWeight = FontWeight.Bold, fontSize = 14.sp)
        }
        return
    }
    Box(
        modifier = Modifier
            .size(width = 34.dp, height = 28.dp)
            .clip(RoundedCornerShape(4.dp))
            .background(p.display)
            .border(1.dp, p.hairlineHi, RoundedCornerShape(4.dp))
            .clickable(onClick = onClick),
        contentAlignment = Alignment.Center
    ) {
        Text(symbol, color = p.ink, fontSize = 14.sp, fontWeight = FontWeight.Bold, fontFamily = dmtMono())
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
    val p = LocalDmtPalette.current
    // Gönderim kökte (physPadMask | virtMask); burada yalnızca sanal tuşlar ve gösterim
    val combined = virtMask or physMask

    fun setBit(bit: Int, down: Boolean) = onBit(bit, down)

    Column(
        modifier = Modifier.fillMaxSize(),
        verticalArrangement = Arrangement.SpaceBetween
    ) {
        // Üst durum bandı
        DmtPanel(
            modifier = Modifier.fillMaxWidth(),
            bg = p.panel,
            edge = p.hairline,
            pad = PaddingValues(12.dp),
            spacing = 6.dp
        ) {
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.SpaceBetween,
                verticalAlignment = Alignment.CenterVertically
            ) {
                Text(
                    "KABLOSUZ GAMEPAD (${if (useBle) "BLE" else "LAN"})",
                    color = p.accent,
                    fontSize = 10.sp,
                    fontWeight = FontWeight.Bold,
                    fontFamily = dmtMono(),
                    letterSpacing = 1.sp
                )
                Text(
                    if (connected) "AKTİF" else "BAĞLI DEĞİL",
                    color = if (connected) p.ok else p.fault,
                    fontSize = 10.sp,
                    fontWeight = FontWeight.Bold,
                    fontFamily = dmtMono()
                )
            }
            Text(
                "DMT-99'u V + POWER ile Konsol modunda açın. Telefona bağlı Xbox / PS / USB kol da otomatik çalışır.",
                color = p.inkMuted,
                fontSize = 11.sp,
                fontFamily = dmtMono()
            )
            KeyValRow("AKTİF BİT MASKESİ", "0x" + combined.toString(16).uppercase(Locale.US).padStart(2, '0'))
        }

        // Orta alan: Sanal D-PAD + A/B butonları
        DmtPanel(
            modifier = Modifier.fillMaxWidth(),
            bg = p.display,
            edge = p.hairlineHi,
            pad = PaddingValues(16.dp),
            spacing = 20.dp,
            radius = 8.dp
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
                    PadHoldButton("▲", (combined and (1 shl 4)) != 0, p.accent, 56.dp, 52.dp) { setBit(1 shl 4, it) }
                    Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                        PadHoldButton("◄", (combined and (1 shl 6)) != 0, p.accent, 56.dp, 52.dp) { setBit(1 shl 6, it) }
                        Box(
                            modifier = Modifier
                                .size(56.dp, 52.dp)
                                .clip(RoundedCornerShape(6.dp))
                                .background(p.panel)
                                .border(1.dp, p.hairline, RoundedCornerShape(6.dp))
                        )
                        PadHoldButton("►", (combined and (1 shl 7)) != 0, p.accent, 56.dp, 52.dp) { setBit(1 shl 7, it) }
                    }
                    PadHoldButton("▼", (combined and (1 shl 5)) != 0, p.accent, 56.dp, 52.dp) { setBit(1 shl 5, it) }
                }

                // Sağ aksiyon butonları (B & A / ATEŞ)
                Column(
                    horizontalAlignment = Alignment.CenterHorizontally,
                    verticalArrangement = Arrangement.spacedBy(14.dp)
                ) {
                    PadHoldButton("A / ATEŞ", (combined and (1 shl 0)) != 0, p.ok, 118.dp, 64.dp) { setBit(1 shl 0, it) }
                    PadHoldButton("B", (combined and (1 shl 1)) != 0, p.hold, 118.dp, 58.dp) { setBit(1 shl 1, it) }
                }
            }

            // Alt SELECT & START tuşları
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.spacedBy(12.dp)
            ) {
                Box(Modifier.weight(1f)) {
                    PadHoldButton("SELECT", (combined and (1 shl 2)) != 0, p.inkMuted, 160.dp, 46.dp, fillWidth = true) { setBit(1 shl 2, it) }
                }
                Box(Modifier.weight(1f)) {
                    PadHoldButton("START", (combined and (1 shl 3)) != 0, p.accent, 160.dp, 46.dp, fillWidth = true) { setBit(1 shl 3, it) }
                }
            }
        }

        // Alt not: VOLT-DOOM & NES eşleşmesi
        Text(
            "NES: D-PAD + A / B / START / SELECT   ·   VOLT-DOOM: D-PAD + ATEŞ",
            color = p.inkDim,
            fontSize = 10.sp,
            fontFamily = dmtMono(),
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
    val p = LocalDmtPalette.current
    if (LocalMaterialStyle.current) {
        Surface(
            modifier = (if (fillWidth) Modifier.fillMaxWidth().height(height) else Modifier.size(width, height)).padPress(onPressChanged),
            shape = RoundedCornerShape(16.dp),
            color = if (pressed) accent.copy(alpha = 0.28f) else p.panel,
            border = BorderStroke(if (pressed) 2.dp else 1.dp, if (pressed) accent else p.hairlineHi)
        ) {
            Box(modifier = Modifier.fillMaxSize(), contentAlignment = Alignment.Center) {
                Text(label, color = if (pressed) accent else p.ink, fontSize = 13.sp, fontWeight = FontWeight.Bold, maxLines = 1, softWrap = false)
            }
        }
        return
    }
    val mod = (if (fillWidth) Modifier.fillMaxWidth().height(height) else Modifier.size(width, height))
        .clip(RoundedCornerShape(8.dp))
        .background(if (pressed) accent.copy(alpha = 0.28f) else p.panel)
        .border(if (pressed) 2.dp else 1.dp, if (pressed) accent else p.hairlineHi, RoundedCornerShape(8.dp))
        .padPress(onPressChanged)
    Box(modifier = mod, contentAlignment = Alignment.Center) {
        Text(
            label,
            color = if (pressed) accent else p.ink,
            fontSize = 13.sp,
            fontWeight = FontWeight.Bold,
            fontFamily = dmtMono(),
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
    val p = LocalDmtPalette.current
    val diffStr = String.format(Locale.US, "%+.1f%%", info.diffPct)
    val diffCol = if (kotlin.math.abs(info.diffPct) <= 5.0) p.ok else p.hold
    DmtPanel(
        modifier = Modifier.fillMaxWidth(),
        bg = p.panel,
        edge = p.hairlineHi,
        pad = PaddingValues(horizontal = 12.dp, vertical = 9.dp),
        spacing = 7.dp
    ) {
        Row(
            modifier = Modifier.fillMaxWidth(),
            horizontalArrangement = Arrangement.SpaceBetween,
            verticalAlignment = Alignment.CenterVertically
        ) {
            Row(horizontalArrangement = Arrangement.spacedBy(8.dp), verticalAlignment = Alignment.CenterVertically) {
                Text("E24 ${info.stdLabel}", color = p.accent, fontSize = 12.sp, fontWeight = FontWeight.Bold, fontFamily = dmtMono())
                Text(diffStr, color = diffCol, fontSize = 11.sp, fontWeight = FontWeight.Bold, fontFamily = dmtMono())
            }
            Text("SMD ${info.smdCode} · ±5%", color = p.inkMuted, fontSize = 11.sp, fontFamily = dmtMono())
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
                            .border(0.5.dp, p.hairlineHi, RoundedCornerShape(2.dp))
                    )
                    Text(b.name, color = p.ink, fontSize = 10.sp, fontFamily = dmtMono())
                }
            }
        }
    }
}

// Basılı tutma jesti (PadHoldButton iki stilde de kullanır)
private fun Modifier.padPress(onPressChanged: (Boolean) -> Unit): Modifier = pointerInput(Unit) {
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
