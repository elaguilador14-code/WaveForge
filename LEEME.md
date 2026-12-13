# WaveForge 0.1 - editor de audio con soporte VST3

## Que puede hacer
- Abrir WAV, AIFF, FLAC, OGG, MP3 (tambien arrastrando el archivo a la ventana).
- Forma de onda con zoom (rueda + Ctrl) y desplazamiento (rueda). Doble clic = seleccionar todo.
- Cortar, copiar, pegar, borrar, silencio, deshacer/rehacer.
- Procesos: normalizar, fade in/out, invertir, +3/-3 dB (sobre la seleccion o todo el audio).
- Reproduccion con bucle. Espacio = reproducir/detener.
- Plugins VST3: Buscar plugins > Elegir efecto > Abrir efecto (ajustar) > Aplicar efecto a la seleccion.
  Mientras reproduces, el efecto se oye en tiempo real.
- Guardar como WAV (24 bit) o FLAC.

## Atajos
Ctrl+O abrir | Ctrl+S guardar | Ctrl+Z / Ctrl+Y deshacer / rehacer | Ctrl+X/C/V | Ctrl+A | Supr | Espacio

## Como obtener el instalador
1. En GitHub crea un repositorio nuevo llamado WaveForge (Public).
2. Sube CMakeLists.txt, LEEME.md y las carpetas Source e installer (Add file > Upload files).
3. Crea a mano el archivo del workflow: Add file > Create new file, nombre
   .github/workflows/build.yml  y pega el contenido del archivo build.yml de este zip.
4. Pestana Actions: espera el tilde verde (varios minutos) y baja WaveForge-Installer.

## Limitaciones de esta primera version
- Un solo efecto a la vez (no hay cadena de efectos todavia).
- Solo VST3 (VST2/.dll antiguos no se soportan).
- Sin multipista, sin espectrograma, sin reduccion de ruido (estan en la hoja de ruta).
- El efecto aplicado no compensa la latencia ni agrega la cola (reverb/delay se cortan al final de la seleccion).
- Licencia: JUCE es gratis para uso personal/open source; para vender el programa se necesita licencia comercial de JUCE.
