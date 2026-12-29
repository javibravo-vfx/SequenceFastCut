# SequenceFastCut

A portable Windows viewer for movie references, shot review and MP4 export.

**[Download SequenceFastCut 0.4.2 • Windows x64 ZIP](https://github.com/javibravo-vfx/SequenceFastCut/releases/download/v0.4.2/SequenceFastCut_0.4.2_Windows_x64_Portable.zip)**

Extract the whole archive and run SequenceFastCut.exe.

## Review controls

| Action | Shortcut |
| --- | --- |
| Loop one shot immediately | Double-click its thumbnail |
| Toggle loop for selected shots or In–Out | R |
| Play or pause | Space |
| Reverse, pause, forward | J, K, L. Repeat J or L for 2× and 4× |
| Previous or next frame | Left / Right, comma / period, or [ / ]. Semicolon also advances |
| Mark range | I / O |
| Zoom around pointer | Ctrl + drag right or left, or scroll wheel |
| Pan | Middle drag or drag the lower overview strip |
| Fit whole movie | F or double-click timeline |

Reverse playback uses successive seeks. Smoothness depends on the source and keyframe interval.

## Reference playlists

Each thumbnail shows the opening frame of its shot. Drag a thumbnail into the open **References** list, enter a name and confirm. Use **Rename** to change an existing name. **Save list** keeps the named ranges for another session. No extra video files are created.

Open a movie and click **References**. Set In and Out for a scene. Optionally run Detect shots and refine the cuts before pressing **+ In / Out**. Give the scene a name. Repeat for other scenes. **Full movie** resets the active range.

- **Play all** plays each saved range once in list order. Ctrl or Shift select entries for **Play selected**.
- **Save list** writes a JSON file such as Dinosaurs.json. Each entry stores the range and a snapshot of its current cuts. To keep revised cuts, add the revised range and remove the old entry. Open the same movie before **Load list**. The filename and duration must match.
- Double-click an entry to load its range. Click **Loop** or press R for the range. Select one or more thumbnails to loop only those shots in movie order. Scrubbing exits loop mode. Seeking between distant shots can introduce a pause. Playback boundaries are approximate.
- Review at 1×, ½× or ¼×. Mute affects preview only. **Options** controls export. Export always uses the active range and all its cuts, independent of playlist and thumbnail selections.

## Split a sequence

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

CMake 3.21+, MSVC 2022, Qt 6.8 Widgets and MultimediaWidgets. See the Windows workflow for deployment. Keep ffmpeg.exe, ffprobe.exe and their shared libraries together in the media subfolder. The workflow uses [BtbN FFmpeg shared builds](https://github.com/BtbN/FFmpeg-Builds) and [Qt](https://www.qt.io/). See [FFmpeg source](https://ffmpeg.org/download.html) and [Qt source](https://download.qt.io/archive/qt/6.8/6.8.3/).
