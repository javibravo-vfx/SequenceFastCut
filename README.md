<div align="center">
  <img src="assets/icon256.png" width="96" alt="SequenceFastCut logo">
  <h1>SequenceFastCut</h1>
</div>

A portable Windows viewer for movie references, shot review and MP4 export.

**[Download SequenceFastCut 0.10.1 • Windows x64 ZIP](https://github.com/javibravo-vfx/SequenceFastCut/releases/download/v0.10.1/SequenceFastCut_0.10.1_Windows_x64_Portable.zip)**

Extract the whole archive and run SequenceFastCut.exe.

## Review controls

**Previous shot** and **Next shot** jump to adjacent shots. During playback, clicking a thumbnail continues playing from that shot. The central play button switches to pause while playing.

The four-square icon toggles Grid. The bookmark icon opens Marks. Each thumbnail shows the shot number on the left and duration in seconds on the right. The mouse wheel zooms the timeline and leaves the current frame unchanged over the viewer.

The amber counter shows the estimated frame number from the start of the movie, starting at zero. The timecode remains visible on the left.

| Action | Shortcut |
| --- | --- |
| Loop one shot immediately | Double-click its thumbnail |
| Switch repeat between sequence and current shot | R or click the repeat icon |
| Switch repeat off | Shift + R or right-click repeat |
| Play or pause | Space |
| Reverse, pause, forward | J, K, L. Repeat J or L for 2× and 4× |
| Previous or next frame | Left / Right or Up / Down by default. Comma / period and [ / ] also step frames. Semicolon advances |
| Navigate and play shots | Click a thumbnail in the strip, grid or Sequences, then use the arrows. Click elsewhere to return to frame stepping |
| Mark range | I / O |
| Zoom to an interval | Ctrl + drag across the timeline and release |
| Zoom around timeline pointer | Scroll wheel |
| Pan | Middle drag or drag the lower overview strip |
| Fit In to Out | Shift + F |
| Split at playhead | S |
| Open frame review | M |
| Show or hide review marks | Shift + M |
| Fit whole movie | F or double-click timeline |

Reverse playback uses successive seeks. Smoothness depends on the source and keyframe interval.

## Frame review

Click the pencil or press **M** to pause on the displayed frame. The bundled [Photo Lite Fast](https://github.com/javibravo-vfx/PhotoLiteFast/tree/bc9ab0fffe00868b1431741b7b1eb500b788c17b) editor opens in a separate window. No separate installation is needed. Use B for pen, S for smooth strokes, A for arrows, L for lines, R for rectangles, O for ellipses, T for text and N for numbered notes. Hold Shift when choosing a drawing shortcut for dashed strokes. Pick a color and stroke width. V selects and moves a mark, Delete removes it and X erases. Ctrl+Z and Ctrl+Y undo and redo. Use the wheel to zoom and middle drag to pan.

Save editable notes with **Ctrl+S** and close the editor window to return to the movie. Use **Copy**, **PNG**, **JPG** or **JPG 4K** for rendered output. The session stores notes at the frame timestamp. **Marks** jumps to a reviewed frame. Existing 0.6 annotations keep their original editor. Video exports remain clean.

The save button next to the pencil writes the displayed frame to your Windows Desktop as a PNG, including visible marks and excluding player controls. Duplicate names get a numeric suffix.

## Repeating and editing shots

The repeat icon changes a setting. It does not start playback or reset the playhead. Blue arrows repeat the sequence and **1** repeats the shot. Double-click a thumbnail to play that shot on repeat immediately. Right-click thumbnails to merge adjacent selected shots, split at the playhead, loop a selection or add it to Sequences.

## Named sequences and references

1. Mark In and Out with I and O. Name the sequence when prompted. The Sequences panel opens with your sequence selected. Use **Name Sequence** to save a range later.
2. Click **Detect shots**. Start with 75% sensitivity and adjust for your footage. Each thumbnail shows the first frame. Double-click a thumbnail to loop it.
3. Drag shots into **Sequences** and name them. These are independent ranges. Reviewing one keeps your original cuts on screen. Redetecting does not move saved references.
4. Ctrl or Shift select entries. **Play selected** plays them once in list order. **Loop selected** repeats them. With **Autoplay** enabled, click a reference to play it. With Autoplay off, click to cue it. Right-click the loop icon to disable repeat. Scrub to return to the movie.
5. Both **Export MP4** menus offer the same choices. The main menu uses timeline shots in movie order. The Sequences menu uses the shots saved in that panel, in list order.
6. Switch sequences in the dropdown. Choose **Full movie** before marking another range. The app keeps a local JSON session per movie path in Windows local application data. **Save list** exports all sequences and references. **Load list** replaces the current session. Open the matching movie first.

## Export MP4

| Menu item | Result |
| --- | --- |
| Selected shots · Separate MP4s | One MP4 per selected shot, retaining its original number |
| All shots · Separate MP4s | One MP4 for every shot in the source list |
| All shots · One MP4 | One continuous MP4 containing the entire list in order |

All three use **Export settings** for codec, size, quality and audio. Handles apply only to separate files. One Video stages clips beside the destination and joins the encoded video without recompressing it. Allow space for temporary clips and the final MP4. Choose an unused filename.

The viewer shows the source resolution and frame rate in the lower-left corner. The badge is excluded from frame captures and MP4s. Check the output dimensions beside Export settings. The progress bar tracks encoded duration across all shots and reserves the final 5% for joining a single video.

Movie, MP4 export and sequence JSON folders are remembered separately in preferences.ini in the app’s local data directory.

## Framing

Pause on a bright frame and open **Export settings**. Check the preview before rendering.

| Preset | Full HD | UHD |
| --- | --- | --- |
| Full frame | 1920 × 1080 | 3840 × 2160 |
| Fit original | Fit inside 1920 × 1080 | Fit inside 3840 × 2160 |
| Wide, example with 111 px bars on a 1920 × 1080 source | 1920 × 858 | 3840 × 1716 |
| Vertical, centered crop | 1080 × 1920 | 2160 × 3840 |

Full frame pads to 16:9. Fit original preserves the entire frame without adding bars. Wide removes symmetric top and bottom bars and derives the height from the remaining image. Vertical crops the center to 9:16 after the same bar removal.

**Detect bars** samples the current frame. Dark shots and subtitles can affect detection. Adjust **Top / bottom** in source pixels per edge. Use zero for a movie without bars. The same crop is used for all shots in an export.

## Split a sequence

1. Drop a local MKV, MP4 or MOV. Pause and set In and Out (exclusive). I / O work outside text fields. For a split, pause on the first frame of the next shot and press **S**. Leave handles at zero to exclude neighboring frames. Detection records frame timestamps and caches thumbnails for reuse while the movie is open. Outside analyzed ranges, stepping uses the source frame rate and video start time. Variable-rate sources can still require verification. At 24000/1001 fps, export uses 2002 audio samples per frame at 48 kHz.
2. Detect shots. Raise sensitivity for missed cuts. Detection replaces manual edits. Flashes can cause extra cuts and gradual transitions can be missed.
3. Click a thumbnail to seek. Shift-select adjacent shots and choose **Merge** to combine them. With one shot selected, Merge removes its starting cut. **Grid** switches between one row and a scrolling grid. Move cut places that boundary at the playhead. **Split** cuts at the playhead.
4. Check the movie and sequence names. Export into an empty folder. Example output is `pelicula_secuencia_toma_0001.mp4`. Handles extend both ends in frames, including beyond the selection where possible. Stop keeps completed files.

## Output

- Output uses a constant frame rate based on the source average. Variable frame rate footage can have duplicated or dropped frames. Keep handles at zero for clean cuts.

- H.264 8-bit 4:2:0 for broad SDR compatibility. 4K playback requires a capable decoder.
- HEVC Main 10 for smaller files or 10-bit sources. Some players require an extra codec. Detected PQ and HLG sources require HEVC. Dynamic HDR and mastering metadata are not guaranteed. Verify HDR on a suitable display.
- Auto preserves the source aspect up to UHD without upscaling square-pixel sources. Variable file size. High is the default. Use Maximum for difficult shadows or grain. Optional first audio stream as AAC stereo.
- NVENC retries via CPU on failure. Color tags are passed through when known. Preview and exported video can look different depending on player color management. Encoding is lossy.

## App icon

[Windows ICO](assets/SequenceFastCut.ico) · [Transparent PNG](assets/icon256.png)

## Build

The Windows workflow checks out a pinned copy of Photo Lite Fast, applies the frame handoff in `scripts/prepare_review.py` to the build copy and compiles the editor with Go. Keep the Review subfolder beside the main executable.

CMake 3.21+, MSVC 2022, Qt 6.8 Widgets and MultimediaWidgets. See the Windows workflow for deployment. Keep ffmpeg.exe, ffprobe.exe and their shared libraries together in the media subfolder. The workflow uses [BtbN FFmpeg shared builds](https://github.com/BtbN/FFmpeg-Builds) and [Qt](https://www.qt.io/). See [FFmpeg source](https://ffmpeg.org/download.html) and [Qt source](https://download.qt.io/archive/qt/6.8/6.8.3/).
