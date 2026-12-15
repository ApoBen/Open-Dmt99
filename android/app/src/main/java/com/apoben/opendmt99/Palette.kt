package com.apoben.opendmt99

import android.content.Context
import androidx.compose.material3.ColorScheme
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.darkColorScheme
import androidx.compose.material3.dynamicDarkColorScheme
import androidx.compose.material3.lightColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.staticCompositionLocalOf
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.lerp
import androidx.compose.ui.graphics.luminance
import androidx.compose.ui.text.font.FontFamily

// Ekran rolleri: Klasik ve Material stilinin ortak renk sözleşmesi
data class DmtPalette(
    val chassis: Color,
    val panel: Color,
    val display: Color,
    val hairline: Color,
    val hairlineHi: Color,
    val accent: Color,
    val hold: Color,
    val ok: Color,
    val fault: Color,
    val ink: Color,
    val inkMuted: Color,
    val inkDim: Color
)

// Klasik: "Precision Instrument" sabit paleti (bugünkü değerler)
val classicPalette = DmtPalette(
    chassis = Color(0xFF090C10),
    panel = Color(0xFF10151C),
    display = Color(0xFF05070A),
    hairline = Color(0xFF1E2631),
    hairlineHi = Color(0xFF2E3A4A),
    accent = Color(0xFF00D4FF),
    hold = Color(0xFFFFB020),
    ok = Color(0xFF00E676),
    fault = Color(0xFFFF3B30),
    ink = Color(0xFFEDF2F7),
    inkMuted = Color(0xFF6B7785),
    inkDim = Color(0xFF3A4451)
)

val LocalDmtPalette = staticCompositionLocalOf { classicPalette }
val LocalMaterialStyle = staticCompositionLocalOf { false }

// Cihaz temaları (themes[].acc), themeIdx 0..8
private val THEME_ACCENTS = arrayOf(
    Color(0xFF58C8F8), Color(0xFF0B5F8A), Color(0xFFFFC080),
    Color(0xFFB0F8C8), Color(0xFF00E5FF), Color(0xFFFF9098),
    Color(0xFFC060FF), Color(0xFFFFF090), Color(0xFF7FDBB0)
)

fun dmtThemeAccent(themeIdx: Int): Color = THEME_ACCENTS[themeIdx.coerceIn(0, 8)]

// Tohumdan ton şeması: ayrı kütüphane yok, siyah/beyaz ile sabit oranlarda karıştırma.
// themeIdx 1 (Kağıt) açık tema; diğerleri koyu.
fun seedColorScheme(seed: Color, light: Boolean): ColorScheme {
    val k = Color.Black
    val w = Color.White
    return if (light) {
        lightColorScheme(
            primary = seed,
            onPrimary = w,
            primaryContainer = lerp(w, seed, 0.2f),
            onPrimaryContainer = lerp(k, seed, 0.2f),
            secondary = lerp(seed, k, 0.25f),
            onSecondary = w,
            secondaryContainer = lerp(w, seed, 0.15f),
            onSecondaryContainer = lerp(k, seed, 0.2f),
            tertiary = lerp(seed, k, 0.4f),
            onTertiary = w,
            background = lerp(w, seed, 0.03f),
            onBackground = lerp(k, seed, 0.1f),
            surface = lerp(w, seed, 0.02f),
            onSurface = lerp(k, seed, 0.1f),
            surfaceVariant = lerp(w, seed, 0.1f),
            onSurfaceVariant = lerp(lerp(k, w, 0.35f), seed, 0.2f),
            surfaceDim = lerp(w, seed, 0.08f),
            surfaceBright = w,
            surfaceContainerLowest = w,
            surfaceContainerLow = lerp(w, seed, 0.03f),
            surfaceContainer = lerp(w, seed, 0.06f),
            surfaceContainerHigh = lerp(w, seed, 0.09f),
            surfaceContainerHighest = lerp(w, seed, 0.12f),
            outline = lerp(lerp(k, w, 0.5f), seed, 0.3f),
            outlineVariant = lerp(w, seed, 0.3f),
            error = Color(0xFFB3261E),
            onError = w
        )
    } else {
        darkColorScheme(
            primary = seed,
            onPrimary = lerp(k, seed, 0.12f),
            primaryContainer = lerp(k, seed, 0.4f),
            onPrimaryContainer = lerp(w, seed, 0.2f),
            secondary = lerp(seed, w, 0.35f),
            onSecondary = lerp(k, seed, 0.12f),
            secondaryContainer = lerp(k, seed, 0.3f),
            onSecondaryContainer = lerp(w, seed, 0.2f),
            tertiary = lerp(seed, w, 0.6f),
            onTertiary = lerp(k, seed, 0.12f),
            background = lerp(k, seed, 0.03f),
            onBackground = lerp(w, seed, 0.08f),
            surface = lerp(k, seed, 0.06f),
            onSurface = lerp(w, seed, 0.08f),
            surfaceVariant = lerp(k, seed, 0.14f),
            onSurfaceVariant = lerp(lerp(k, w, 0.6f), seed, 0.2f),
            surfaceDim = lerp(k, seed, 0.04f),
            surfaceBright = lerp(k, seed, 0.2f),
            surfaceContainerLowest = lerp(k, seed, 0.02f),
            surfaceContainerLow = lerp(k, seed, 0.08f),
            surfaceContainer = lerp(k, seed, 0.10f),
            surfaceContainerHigh = lerp(k, seed, 0.14f),
            surfaceContainerHighest = lerp(k, seed, 0.18f),
            outline = lerp(lerp(k, w, 0.45f), seed, 0.3f),
            outlineVariant = lerp(k, seed, 0.35f),
            error = Color(0xFFFFB4AB),
            onError = Color(0xFF690005)
        )
    }
}

// Klasik şema: eski MaterialTheme ayarının aynısı
fun classicColorScheme(): ColorScheme = darkColorScheme(
    primary = classicPalette.accent,
    background = classicPalette.chassis,
    surface = classicPalette.panel,
    onBackground = classicPalette.ink,
    onSurface = classicPalette.ink
)

// Material stilde tüm roller şemadan; Klasik'te sabit palet kullanılır
fun dmtColorScheme(material: Boolean, wallpaper: Boolean, themeIdx: Int, context: Context): ColorScheme = when {
    !material -> classicColorScheme()
    wallpaper -> dynamicDarkColorScheme(context)
    else -> seedColorScheme(dmtThemeAccent(themeIdx), light = themeIdx == 1)
}

// Anlamsal renkler (HOLD amber, REL/OK yeşil, hata kırmızı) her stilde sabit kalır.
// Açık yüzeyde (Kağıt) aynı tonlar okunsun diye koyulaştırılmış varyantları kullanılır.
fun materialPalette(cs: ColorScheme): DmtPalette {
    val light = cs.surface.luminance() > 0.5f
    return DmtPalette(
        chassis = cs.background,
        panel = cs.surfaceContainer,
        display = cs.surfaceContainerLowest,
        hairline = cs.outlineVariant,
        hairlineHi = cs.outline,
        accent = cs.primary,
        hold = if (light) Color(0xFF8A5A00) else classicPalette.hold,
        ok = if (light) Color(0xFF1B7A3A) else classicPalette.ok,
        fault = if (light) Color(0xFFB3261E) else classicPalette.fault,
        ink = cs.onSurface,
        inkMuted = cs.onSurfaceVariant,
        inkDim = cs.outline
    )
}

@Composable
fun DmtTheme(scheme: ColorScheme, palette: DmtPalette, material: Boolean, content: @Composable () -> Unit) {
    MaterialTheme(colorScheme = scheme) {
        CompositionLocalProvider(
            LocalDmtPalette provides palette,
            LocalMaterialStyle provides material,
            content = content
        )
    }
}

// Klasik: monospace; Material: sistem yazı tipi
@Composable
fun dmtMono(): FontFamily = if (LocalMaterialStyle.current) FontFamily.Default else FontFamily.Monospace
