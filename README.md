# Bree6 Panel (VST3)

Panel de control MIDI en C++/JUCE para Bree6 con:
- Selectores directos de **Banco (CC0)**, **Sub-banco (CC32)** y **Preset (Program Change)** sin necesidad de botón *Sync*.
- Botones **- / +** y **encoder rotatorio** para pasar presets.
- Sincronización bidireccional de los 39 parámetros CC hacia el VST3/DAW.
- Arpegiador y secuenciador (según el Bree6 Keyboard), sincronizables con el DAW.

## Compilar automáticamente con GitHub Actions (sin instalar Visual Studio)
1. Subí estos archivos a un repositorio nuevo en tu cuenta de GitHub.
2. Andá a la pestaña **Actions** del repositorio.
3. Si no empezó solo, elegí **Build Bree6 Panel VST3** y hacé clic en **Run workflow**.
4. Cuando termine (tilde verde), descargá `Bree6-Panel-Windows-VST3` desde la sección **Artifacts**.
5. Copiá la carpeta `Bree6 Panel.vst3` a `C:\Program Files\Common Files\VST3\`.
