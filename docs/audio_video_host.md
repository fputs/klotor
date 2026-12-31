# Native Audio & Video Hosts (`src/host_ffi.blood`, `c_host/kl_audio.c`, `c_host/kl_video.c`)

## Cross-Platform Portability Contract

Both C hosts adhere strictly to ISO C11 (`-std=c11 -Wpedantic -Wvla -Wall -Wextra`) with zero POSIX-only headers or APIs, targeting both **Linux** (`openal`, `m`) and **Windows** (`OpenAL32`) via `package.blood`'s `Ffi.{common, linux, windows}` link blocks. FFmpeg resampler setup supports both modern `AVChannelLayout` (`swr_alloc_set_opts2`, FFmpeg 6/7/8) and legacy channel masks (FFmpeg 5).

## Audio Host (`AudioHostSys` / `c_host/kl_audio.c`)

Wraps **OpenAL Soft** and **FFmpeg** (`libavformat`, `libavcodec`, `libavutil`, `libswresample`) behind opaque 1-based `u32` buffer (`KL_MAX_AUDIO_BUFS = 512`) and source (`KL_MAX_AUDIO_SRCS = 128`) handles:

- **Lifecycle:** `kl_audio_init(headless)` opens the default OpenAL device and configures `AL_INVERSE_DISTANCE_CLAMPED` attenuation; in headless mode or when no audio hardware is available, OpenAL output is skipped gracefully while FFmpeg decoding still runs cleanly. `kl_audio_shutdown()` releases all sources, buffers, context, and device.
- **In-memory FFmpeg decoding (`kl_audio_decode_buffer`, `kl_audio_probe_info`):** Feeds Miles-normalized audio slices through a read-only `AVIOContext` (zero temporary files), decodes MP3 / PCM / IMA-ADPCM / Ogg, resamples via `libswresample` to signed 16-bit PCM (mono when `force_mono != 0` for 3D OpenAL spatialization, else stereo), and uploads to an OpenAL buffer.
- **Spatialization & lip-sync timing:**
  - `kl_audio_set_listener(pos3, fwd3, up3)` keeps the OpenAL listener aligned with the Z-up camera every frame.
  - `kl_audio_play_2d` (music/ambient beds) and `kl_audio_play_3d` (`.uts` emitters, door SFX, NPC voices) automatically recycle stopped sources.
  - `kl_audio_source_sec(src_id)` queries `AL_SEC_OFFSET` to lock `.lip` facial viseme playback to live voice audio.

## Bink Video Host (`VideoHostSys` / `c_host/kl_video.c`)

Wraps **FFmpeg** (`libavformat`, `libavcodec`, `libswscale`, `libswresample`) and **OpenAL Soft** streaming buffers behind opaque 1-based `u32` handles (`KL_MAX_VIDEOS = 4`):

- **`kl_video_open(path, headless)`:** Opens `.bik` cutscenes via `avformat_open_input` (UTF-8 safe on Windows and Linux), initializes `SwsContext` (`AV_PIX_FMT_RGBA`), and—when an audio track is present and OpenAL is active—creates a 12-buffer OpenAL streaming source queue (`SwrContext` → `S16` stereo).
- **`kl_video_info(handle, out_info)`:** Writes `[width, height, fps_num, fps_den]`.
- **`kl_video_next_frame(handle, out_rgba)`:** Pumps demuxed packets until the next video frame decodes (streaming interleaved audio packets into OpenAL simultaneously), scales video to RGBA8 into `out_rgba`, and returns `1` (frame ready), `0` (EOF), or `2` (error).
- **`kl_video_close(handle)`:** Stops and frees the OpenAL streaming source/buffers and all FFmpeg contexts.
