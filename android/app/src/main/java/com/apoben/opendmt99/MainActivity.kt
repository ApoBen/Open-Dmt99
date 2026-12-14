package com.apoben.opendmt99

import android.Manifest
import android.content.Intent
import android.graphics.Bitmap
import android.net.Uri
import android.os.Build
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.compose.setContent
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.asImageBitmap
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.core.content.FileProvider
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch
import java.io.File
import java.io.FileOutputStream
import java.text.SimpleDateFormat
import java.util.*

private val BgDark = Color(0xFF0D1117)
private val CardDark = Color(0xFF161B22)
private val BorderDark = Color(0xFF30363D)
private val AccentBlue = Color(0xFF58A6FF)
private val OkGreen = Color(0xFF3FB950)
private val WarnRed = Color(0xFFF85149)
private val TextMain = Color(0xFFE6EDF3)
private val TextDim = Color(0xFF8B949E)

class MainActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContent {
            MaterialTheme(
                colorScheme = darkColorScheme(
                    primary = AccentBlue,
                    background = BgDark,
                    surface = CardDark,
                    onBackground = TextMain,
                    onSurface = TextMain
                )
            ) {
                OpenDmt99App()
            }
        }
    }
}

@Composable
fun OpenDmt99App() {
    val context = LocalContext.current
    val scope = rememberCoroutineScope()
    val wifi = remember { WifiClient() }

    var tab by remember { mutableIntStateOf(0) }
    var useBle by remember { mutableStateOf(false) }
    var wifiIp by remember { mutableStateOf("192.168.0.70") }
    var connStatus by remember { mutableStateOf("Bağlantı bekleniyor...") }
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
    var ssMsg by remember { mutableStateOf("") }

    var statusJson by remember { mutableStateOf("") }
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
            onState = { msg, ok -> connStatus = msg; connected = ok },
            onReading = { r -> onNewReading(r) }
        )
    }

    DisposableEffect(Unit) {
        onDispose { bleClient.disconnect() }
    }

    val permLauncher = rememberLauncherForActivityResult(
        ActivityResultContracts.RequestMultiplePermissions()
    ) { granted ->
        if (granted.values.all { it }) {
            useBle = true
            bleClient.startScan()
        } else {
            connStatus = "Bluetooth izni reddedildi"
        }
    }

    val otaPicker = rememberLauncherForActivityResult(
        ActivityResultContracts.GetContent()
    ) { uri: Uri? ->
        if (uri == null) return@rememberLauncherForActivityResult
        scope.launch {
            otaBusy = true
            otaMsg = "Dosya okunuyor ve gönderiliyor..."
            val bytes = context.contentResolver.openInputStream(uri)?.use { it.readBytes() }
            if (bytes == null || bytes.isEmpty()) {
                otaMsg = "Dosya okunamadı"
                otaBusy = false
                return@launch
            }
            val res = wifi.uploadBinary(wifiIp.trim(), otaEndpoint, bytes)
            otaMsg = res.fold(
                onSuccess = { "Başarılı (${bytes.size} B): $it" },
                onFailure = { "Hata: ${it.message}" }
            )
            otaBusy = false
        }
    }

    // Wi-Fi 4 Hz canlı okuma döngüsü (BLE kapalıyken)
    LaunchedEffect(useBle, wifiIp) {
        if (useBle) return@LaunchedEffect
        bleClient.disconnect()
        while (!useBle) {
            val res = wifi.fetchMeter(wifiIp.trim())
            res.onSuccess { r ->
                connected = true
                connStatus = "Wi-Fi bağlı ($wifiIp)"
                onNewReading(r)
            }.onFailure {
                connected = false
                connStatus = "Wi-Fi bekleniyor ($wifiIp)"
            }
            delay(250)
        }
    }

    Scaffold(
        containerColor = BgDark,
        topBar = {
            Row(
                modifier = Modifier
                    .fillMaxWidth()
                    .background(CardDark)
                    .padding(horizontal = 16.dp, vertical = 12.dp),
                verticalAlignment = Alignment.CenterVertically,
                horizontalArrangement = Arrangement.SpaceBetween
            ) {
                Column {
                    Text("OPEN-DMT99", color = AccentBlue, fontWeight = FontWeight.Bold, fontSize = 18.sp)
                    Text(connStatus, color = if (connected) OkGreen else TextDim, fontSize = 12.sp)
                }
                Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    Box(
                        modifier = Modifier
                            .clip(RoundedCornerShape(8.dp))
                            .background(BgDark)
                            .border(1.dp, BorderDark, RoundedCornerShape(8.dp))
                            .padding(horizontal = 10.dp, vertical = 4.dp)
                    ) {
                        Text("${reading.battery}%", color = TextMain, fontSize = 13.sp, fontWeight = FontWeight.SemiBold)
                    }
                }
            }
        },
        bottomBar = {
            NavigationBar(containerColor = CardDark) {
                val labels = listOf("Ölçüm", "Ekran", "Kayıt", "Ayar/OTA")
                labels.forEachIndexed { idx, label ->
                    NavigationBarItem(
                        selected = tab == idx,
                        onClick = { tab = idx },
                        icon = { Text(listOf("⚡", "📷", "📊", "⚙")[idx], fontSize = 18.sp) },
                        label = { Text(label, fontSize = 11.sp) }
                    )
                }
            }
        }
    ) { pad ->
        Box(modifier = Modifier.fillMaxSize().padding(pad).padding(14.dp)) {
            when (tab) {
                0 -> LiveMeterTab(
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
                    bitmap = ssBitmap,
                    busy = ssBusy,
                    msg = ssMsg,
                    onCapture = {
                        scope.launch {
                            ssBusy = true; ssMsg = "DMT-99 ekranı çekiliyor..."
                            val res = wifi.fetchScreenshot(wifiIp.trim())
                            res.onSuccess { bmp -> ssBitmap = bmp; ssMsg = "320×240 ekran görüntüsü alındı" }
                                .onFailure { e -> ssMsg = "Hata: ${e.message}" }
                            ssBusy = false
                        }
                    },
                    onShare = {
                        val bmp = ssBitmap ?: return@ScreenshotTab
                        val f = File(context.cacheDir, "dmt99_screen_${System.currentTimeMillis()}.png")
                        FileOutputStream(f).use { bmp.compress(Bitmap.CompressFormat.PNG, 100, it) }
                        val uri = FileProvider.getUriForFile(context, "${context.packageName}.fileprovider", f)
                        val intent = Intent(Intent.ACTION_SEND).apply {
                            type = "image/png"
                            putExtra(Intent.EXTRA_STREAM, uri)
                            addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION)
                        }
                        context.startActivity(Intent.createChooser(intent, "Ekran Görüntüsünü Paylaş"))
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
                3 -> SettingsOtaTab(
                    useBle = useBle,
                    wifiIp = wifiIp,
                    statusJson = statusJson,
                    otaBusy = otaBusy,
                    otaMsg = otaMsg,
                    onIpChange = { wifiIp = it },
                    onConnectBle = {
                        val perms = if (Build.VERSION.SDK_INT >= 31) {
                            arrayOf(Manifest.permission.BLUETOOTH_SCAN, Manifest.permission.BLUETOOTH_CONNECT)
                        } else {
                            arrayOf(Manifest.permission.ACCESS_FINE_LOCATION)
                        }
                        permLauncher.launch(perms)
                    },
                    onConnectWifi = {
                        useBle = false
                        bleClient.disconnect()
                    },
                    onRefreshStatus = {
                        scope.launch {
                            statusJson = wifi.fetchStatus(wifiIp.trim()).getOrElse { "Hata: ${it.message}" }
                        }
                    },
                    onPickOta = { ep ->
                        otaEndpoint = ep
                        otaPicker.launch("*/*")
                    }
                )
            }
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
    Column(verticalArrangement = Arrangement.spacedBy(12.dp), modifier = Modifier.fillMaxSize()) {
        // Ana dijital ölçüm kartı
        Column(
            modifier = Modifier
                .fillMaxWidth()
                .clip(RoundedCornerShape(16.dp))
                .background(CardDark)
                .border(1.dp, if (reading.isHv || reading.isShort) WarnRed else BorderDark, RoundedCornerShape(16.dp))
                .padding(18.dp)
        ) {
            Row(modifier = Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceBetween) {
                Text(reading.modeName, color = AccentBlue, fontSize = 15.sp, fontWeight = FontWeight.SemiBold)
                Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                    if (reading.isHv) BadgePill("HV!", WarnRed)
                    if (reading.isShort) BadgePill("KISA DEVRE", WarnRed)
                    if (reading.isHold) BadgePill("HOLD", AccentBlue)
                    if (reading.isRel) BadgePill("REL", OkGreen)
                }
            }
            Spacer(Modifier.height(10.dp))
            Row(
                verticalAlignment = Alignment.Bottom,
                horizontalArrangement = Arrangement.End,
                modifier = Modifier.fillMaxWidth()
            ) {
                Text(
                    text = reading.formattedValue,
                    color = if (reading.isHv || reading.isShort) WarnRed else TextMain,
                    fontSize = 54.sp,
                    fontWeight = FontWeight.Bold,
                    fontFamily = FontFamily.Monospace
                )
                Spacer(Modifier.width(8.dp))
                Text(
                    text = reading.unitStr,
                    color = AccentBlue,
                    fontSize = 24.sp,
                    fontWeight = FontWeight.SemiBold,
                    modifier = Modifier.padding(bottom = 8.dp)
                )
            }
        }

        // Min / Ort / Maks kartları
        Row(horizontalArrangement = Arrangement.spacedBy(8.dp), modifier = Modifier.fillMaxWidth()) {
            StatCard("MİN", statMin?.let { String.format(Locale.US, "%.3f", it) } ?: "--", Modifier.weight(1f))
            StatCard("ORT", statAvg?.let { String.format(Locale.US, "%.3f", it) } ?: "--", Modifier.weight(1f))
            StatCard("MAKS", statMax?.let { String.format(Locale.US, "%.3f", it) } ?: "--", Modifier.weight(1f))
        }

        // Canlı grafik (son 120 örnek)
        Column(
            modifier = Modifier
                .fillMaxWidth()
                .weight(1f)
                .clip(RoundedCornerShape(16.dp))
                .background(CardDark)
                .border(1.dp, BorderDark, RoundedCornerShape(16.dp))
                .padding(12.dp)
        ) {
            Row(modifier = Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.SpaceBetween, verticalAlignment = Alignment.CenterVertically) {
                Text("Canlı Grafik (${history.size} örnek)", color = TextDim, fontSize = 12.sp)
                TextButton(onClick = onResetStats, contentPadding = PaddingValues(horizontal = 8.dp, vertical = 0.dp)) {
                    Text("Sıfırla", fontSize = 12.sp)
                }
            }
            Canvas(modifier = Modifier.fillMaxSize()) {
                val w = size.width
                val h = size.height
                // Yatay ızgara çizgileri
                for (i in 0..4) {
                    val y = h * i / 4f
                    drawLine(BorderDark, Offset(0f, y), Offset(w, y), strokeWidth = 1f)
                }
                if (history.size >= 2) {
                    val minV = history.min()
                    val maxV = history.max()
                    val span = (maxV - minV).let { if (it < 1e-6) 1.0 else it }
                    val path = Path()
                    history.forEachIndexed { i, v ->
                        val x = w * i / (history.size - 1).toFloat()
                        val y = h - ((v - minV) / span * (h - 16f) + 8f).toFloat()
                        if (i == 0) path.moveTo(x, y) else path.lineTo(x, y)
                    }
                    drawPath(path, AccentBlue, style = Stroke(width = 4f))
                }
            }
        }
    }
}

@Composable
private fun BadgePill(text: String, color: Color) {
    Box(
        modifier = Modifier
            .clip(RoundedCornerShape(6.dp))
            .background(color.copy(alpha = 0.2f))
            .border(1.dp, color, RoundedCornerShape(6.dp))
            .padding(horizontal = 7.dp, vertical = 2.dp)
    ) {
        Text(text, color = color, fontSize = 11.sp, fontWeight = FontWeight.Bold)
    }
}

@Composable
private fun StatCard(label: String, value: String, modifier: Modifier) {
    Column(
        modifier = modifier
            .clip(RoundedCornerShape(12.dp))
            .background(CardDark)
            .border(1.dp, BorderDark, RoundedCornerShape(12.dp))
            .padding(10.dp),
        horizontalAlignment = Alignment.CenterHorizontally
    ) {
        Text(label, color = TextDim, fontSize = 11.sp)
        Text(value, color = TextMain, fontSize = 15.sp, fontWeight = FontWeight.SemiBold, fontFamily = FontFamily.Monospace)
    }
}

@Composable
private fun ScreenshotTab(
    bitmap: Bitmap?,
    busy: Boolean,
    msg: String,
    onCapture: () -> Unit,
    onShare: () -> Unit
) {
    Column(verticalArrangement = Arrangement.spacedBy(12.dp), modifier = Modifier.fillMaxSize()) {
        Row(horizontalArrangement = Arrangement.spacedBy(10.dp), modifier = Modifier.fillMaxWidth()) {
            Button(onClick = onCapture, enabled = !busy, modifier = Modifier.weight(1f)) {
                Text(if (busy) "Çekiliyor..." else "Ekran Görüntüsü Al")
            }
            OutlinedButton(onClick = onShare, enabled = bitmap != null) {
                Text("Paylaş")
            }
        }
        if (msg.isNotEmpty()) Text(msg, color = TextDim, fontSize = 13.sp)
        Box(
            modifier = Modifier
                .fillMaxWidth()
                .aspectRatio(320f / 240f)
                .clip(RoundedCornerShape(14.dp))
                .background(CardDark)
                .border(1.dp, BorderDark, RoundedCornerShape(14.dp)),
            contentAlignment = Alignment.Center
        ) {
            if (bitmap != null) {
                Image(bitmap = bitmap.asImageBitmap(), contentDescription = "DMT-99 Ekran", modifier = Modifier.fillMaxSize())
            } else {
                Text("DMT-99 ekranını kablosuz çekmek için butona basın", color = TextDim, fontSize = 13.sp)
            }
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
            Button(
                onClick = onToggle,
                colors = ButtonDefaults.buttonColors(containerColor = if (recording) WarnRed else OkGreen),
                modifier = Modifier.weight(1f)
            ) {
                Text(if (recording) "Durdur (${logs.size})" else "Kayıt Başlat")
            }
            OutlinedButton(onClick = onExportCsv, enabled = logs.isNotEmpty()) { Text("CSV") }
            OutlinedButton(onClick = onClear, enabled = logs.isNotEmpty()) { Text("Sil") }
        }
        LazyColumn(
            modifier = Modifier
                .fillMaxSize()
                .clip(RoundedCornerShape(12.dp))
                .background(CardDark)
                .border(1.dp, BorderDark, RoundedCornerShape(12.dp))
                .padding(8.dp)
        ) {
            items(logs.take(200)) { e ->
                Row(
                    modifier = Modifier.fillMaxWidth().padding(vertical = 4.dp),
                    horizontalArrangement = Arrangement.SpaceBetween
                ) {
                    Text(fmt.format(Date(e.timestampMs)), color = TextDim, fontSize = 12.sp, fontFamily = FontFamily.Monospace)
                    Text(e.mode, color = AccentBlue, fontSize = 12.sp)
                    Text("${e.formatted} ${e.unit}", color = TextMain, fontSize = 13.sp, fontFamily = FontFamily.Monospace)
                }
            }
        }
    }
}

@Composable
private fun SettingsOtaTab(
    useBle: Boolean,
    wifiIp: String,
    statusJson: String,
    otaBusy: Boolean,
    otaMsg: String,
    onIpChange: (String) -> Unit,
    onConnectBle: () -> Unit,
    onConnectWifi: () -> Unit,
    onRefreshStatus: () -> Unit,
    onPickOta: (String) -> Unit
) {
    Column(verticalArrangement = Arrangement.spacedBy(12.dp), modifier = Modifier.fillMaxSize()) {
        Text("Bağlantı Modu", color = AccentBlue, fontWeight = FontWeight.Bold)
        Row(horizontalArrangement = Arrangement.spacedBy(8.dp), modifier = Modifier.fillMaxWidth()) {
            Button(onClick = onConnectBle, modifier = Modifier.weight(1f)) {
                Text(if (useBle) "BLE Aktif" else "BLE Tara (Open-DMT99)")
            }
            OutlinedButton(onClick = onConnectWifi, modifier = Modifier.weight(1f)) {
                Text(if (!useBle) "Wi-Fi Aktif" else "Wi-Fi'ye Geç")
            }
        }
        OutlinedTextField(
            value = wifiIp,
            onValueChange = onIpChange,
            label = { Text("ESP32 Wi-Fi IP") },
            singleLine = true,
            modifier = Modifier.fillMaxWidth()
        )
        OutlinedButton(onClick = onRefreshStatus, modifier = Modifier.fillMaxWidth()) {
            Text("Cihaz Durumunu Sorgula (/status)")
        }
        if (statusJson.isNotEmpty()) {
            Text(statusJson, color = TextDim, fontSize = 11.sp, fontFamily = FontFamily.Monospace)
        }
        HorizontalDivider(color = BorderDark)
        Text("Kablosuz OTA Güncelleme Merkezi", color = AccentBlue, fontWeight = FontWeight.Bold)
        Row(horizontalArrangement = Arrangement.spacedBy(8.dp), modifier = Modifier.fillMaxWidth()) {
            Button(onClick = { onPickOta("/rvswd/flash") }, enabled = !otaBusy, modifier = Modifier.weight(1f)) {
                Text("DMT-99 .BIN")
            }
            OutlinedButton(onClick = { onPickOta("/ota/esp32") }, enabled = !otaBusy, modifier = Modifier.weight(1f)) {
                Text("ESP32 .BIN")
            }
        }
        if (otaMsg.isNotEmpty()) Text(otaMsg, color = OkGreen, fontSize = 12.sp)
    }
}
