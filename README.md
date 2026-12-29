# SequenceFastCut

Windows x64 portable beta. Split a selected movie range into individual MP4 shots.

[Windows builds](https://github.com/javibravo-vfx/SequenceFastCut/actions/workflows/windows.yml) • Sign in to GitHub, open a successful run and download **SequenceFastCut-win64** under Artifacts. Extract the entire ZIP and run SequenceFastCut.exe.

1. Drop a local MKV, MP4 or MOV. Pause and set In and Out (exclusive). I / O work outside text fields. Arrow stepping uses the average frame duration and is approximate.
2. Detect shots. Raise sensitivity for missed cuts. Detection replaces manual edits. Flashes can cause extra cuts and gradual transitions can be missed.
3. Click a thumbnail to seek. Merge removes its starting cut. Move cut places that boundary at the playhead. + Cut splits at the playhead.
4. Edit movie and sequence names. Export into an empty folder. Example output is `pelicula_secuencia_toma_0001.mp4`. Handles extend both ends in frames, including beyond the selection where possible. Stop keeps completed files.

## Output

- H.264 8-bit 4:2:0 for broad SDR compatibility. 4K playback requires a capable decoder.
- HEVC Main 10 for smaller files or 10-bit sources. Some players require an extra codec. Detected PQ and HLG sources require HEVC. Dynamic HDR and mastering metadata are not guaranteed. Verify HDR on a suitable display.
- Auto keeps source dimensions up to UHD without upscaling. Explicit 1080p / UHD presets resize to fit 1920 × 1080 or 3840 × 2160. Full + bars adds black padding, Fit keeps only the proportional frame. A 2.40:1 image becomes 1920 × 800 or 3840 × 1600 in Fit. Bars already encoded into the movie remain. Variable file size. High is the default. Use Maximum for difficult shadows or grain. Optional first audio stream as AAC stereo.
- NVENC retries via CPU on failure. Color tags are passed through when known. Preview and exported video can look different depending on player color management. Encoding is lossy.

## Build

CMake 3.21+, MSVC 2022, Qt 6.8 Widgets and MultimediaWidgets. See the Windows workflow for deployment. Keep ffmpeg.exe and ffprobe.exe beside the application. The workflow uses [Gyan FFmpeg essentials](https://www.gyan.dev/ffmpeg/builds/) and [Qt](https://www.qt.io/). See [FFmpeg source](https://ffmpeg.org/download.html) and [Qt source](https://download.qt.io/archive/qt/6.8/6.8.3/).
