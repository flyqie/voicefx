# Effect list

Effect IDs are passed to `voicefx_set_effect()` / `voicefx_process()`. This release defines 63 IDs, all ready to use.

- Channels: number of internal playback channels summed into the mono output. Input and output are always mono.
- Tail: recommended silence to append to the output (seconds) so reverb and echo tails are preserved. `voicefx_process()` appends it automatically; with the streaming API, the caller pads the input with zeros according to this column.
- Music effects use built-in backing tracks `track_01`–`track_09` by default. Replace them via `voicefx_set_bgm()` / `voicefx_options.bgm_*`, or disable them via `voicefx_options.no_bgm`.

| ID | Identifier | Channels | Tail (s) | Description |
| ---: | --- | ---: | ---: | --- |
| 1001 | `vf_passthrough` | 1 | 0 | Passthrough; no processing |
| 1002 | `vf_pitch_x2` | 1 | 0 | Pitch shift ×2.0 |
| 1003 | `vf_robot_echo` | 1 | 1 | Playback rate reduced to 0.833×, with echo and flanger |
| 1004 | `vf_robot_deep` | 1 | 1 | Playback rate 0.85×, with echo and flanger |
| 1005 | `vf_speed_x2` | 1 | 0 | Double-speed playback (×2) |
| 1006 | `vf_slow_drift` | 1 | 0 | Playback rate 0.48×, with pitch shift ×2.0 |
| 1007 | `vf_dark_echo` | 1 | 1 | Playback rate 0.8×, with echo and flanger |
| 1008 | `vf_reverse` | 1 | 0 | Reverse playback |
| 1009 | `vf_low_growl` | 1 | 0 | Playback rate 0.75×, pitch shift 0.75 |
| 1010 | `vf_fast_low` | 1 | 0 | Playback rate 1.67×, pitch shift 0.6 |
| 1011 | `vf_slow_deep` | 1 | 0 | Playback rate 0.75× |
| 1012 | `vf_phone_band` | 1 | 0 | 5 kHz band-pass, with compression and light distortion |
| 1013 | `vf_small_room` | 1 | 2 | Reverb |
| 1014 | `vf_hall_reverb` | 1 | 3 | Long reverb |
| 1015 | `vf_long_echo` | 1 | 3 | Echo, 450 ms |
| 1016 | `vf_tremolo_slow` | 1 | 0 | Tremolo, 12 Hz |
| 1017 | `vf_low_wobble` | 1 | 0 | Playback rate 0.75×, pitch 1.0, with pitch modulation |
| 1018 | `vf_pitch_bright` | 1 | 0 | Pitch shift 1.6 |
| 1019 | `vf_high_vibrato` | 1 | 0 | Pitch shift 2.0, with pitch and amplitude wobble |
| 1020 | `vf_pitch_wobble` | 1 | 0 | Pitch shift 1.0, with pitch modulation |
| 1021 | `vf_pitch_wobble_high` | 1 | 0 | Pitch shift 1.0, with pitch modulation |
| 1022 | `vf_dark_hall` | 1 | 3 | Playback rate 0.75×, with reverb and light echo |
| 1023 | `vf_horn_drive` | 1 | 0 | 600–2600 Hz band-pass, distortion 0.9 |
| 1024 | `vf_haunted_hall` | 1 | 2 | Playback rate 0.8×, with reverb and echo |
| 1025 | `vf_spin_mod` | 1 | 0 | Pitch shift 1.0, with periodic pitch and amplitude modulation |
| 1026 | `vf_pitch_deep` | 1 | 0 | Pitch shift 0.64 |
| 1027 | `vf_robot_lead` | 1 | 0 | Playback rate 0.8×, with echo and flanger |
| 1028 | `vf_heavy_chain` | 1 | 0 | Playback rate 0.75×, with echo, flanger, band-pass and distortion 0.5 |
| 1029 | `vf_robot_mod` | 1 | 1 | Echo and flanger, with pitch modulation |
| 1030 | `vf_speed_high` | 1 | 0 | Playback rate 1.6× |
| 1031 | `vf_machine_mod` | 1 | 1 | Echo, tremolo, flanger and pitch 0.9 |
| 1032 | `vf_pitch_drop` | 1 | 0 | Pitch drops in two stages over the playback progress |
| 1033 | `vf_pitch_rise` | 1 | 0 | Pitch rises rapidly over the playback progress |
| 1034 | `vf_slow_pitch_x2` | 1 | 0 | Playback rate 0.7×, with pitch shift ×2.0 |
| 1035 | `vf_dual_pitch_x2` | 1 | 0 | Playback rate 0.85×, two-stage pitch shift ×2.0 |
| 1036 | `vf_dual_pitch_deep` | 1 | 0 | Playback rate 0.8×, pitch shift 0.6 and 2.0 |
| 1037 | `vf_slow_crawl` | 1 | 0 | Playback rate 0.45× |
| 1038 | `vf_submerged` | 1 | 1 | Reverb, 700 Hz band-pass and compression |
| 1039 | `vf_conv_width_up` | 2 | 1 | Convolution reverb; right channel pitch 1.2599 |
| 1040 | `vf_conv_echo_up` | 2 | 2 | Playback rate 0.7×, convolution reverb echo, right channel pitch 1.2 |
| 1041 | `vf_split_detune_low` | 2 | 0 | Left channel pitch 0.7, right channel inverted pitch 0.644 |
| 1042 | `vf_triple_detune` | 3 | 0 | Three channels; left/right channel pitch 0.8 / 1.2 |
| 1043 | `vf_high_tremolo` | 2 | 0 | Main channel pitch 2.0 (dry 1.2×), with tremolo |
| 1044 | `vf_triple_high` | 3 | 1 | Three channels at different pitches summed, overall pitch raised |
| 1045 | `vf_triple_conv` | 3 | 2 | Three channels at different pitches summed, with convolution reverb |
| 1046 | `vf_mask_drive` | 1 | 0 | 5 kHz band-pass, distortion 0.95, pitch 0.68 |
| 1047 | `vf_vocoder_triad` | 1 | 0 | Vocoder with three carriers at 261.63 / 329.63 / 392 Hz |
| 1048 | `vf_vocoder_seq` | 1 | 0 | Vocoder with a single carrier; pitch follows a timed sequence |
| 1049 | `vf_pitch_soft_high` | 1 | 0 | Pitch shift 1.3 and 1.1 |
| 1050 | `vf_pitch_layers` | 1 | 0 | Pitch shift 0.6, 0.8 and 2.0 |
| 1051 | `vf_bitcrush` | 1 | 0 | 8-bit quantization (4096 Hz hold rate), 4096 Hz low-pass |
| 1052 | `vf_ring_robot` | 1 | 1 | Pitch 1.2, 24 Hz ring modulation, echo, EQ, reverb, flanger and distortion |
| 1053 | `vf_vocoder_low` | 1 | 1 | 60 Hz vocoder, EQ and reverb |
| 1054 | `vf_radio_band` | 1 | 0 | Multiband EQ, distortion, parametric EQ, limiter and band-pass |
| 2001 | `vf_music_01` | 1 | 0 | Music effect using built-in backing track `track_01` |
| 2002 | `vf_music_02` | 1 | 0 | Music effect using built-in backing track `track_02` |
| 2003 | `vf_music_03` | 1 | 0 | Music effect using built-in backing track `track_03` |
| 2004 | `vf_music_04` | 1 | 0 | Music effect using built-in backing track `track_04` |
| 2005 | `vf_music_05` | 1 | 3 | Music effect using built-in backing track `track_05`, with 697.67 ms echo |
| 2006 | `vf_music_06` | 1 | 0 | Music effect using built-in backing track `track_06` |
| 2007 | `vf_music_07` | 1 | 0 | Music effect using built-in backing track `track_07`, with pitch shift |
| 2008 | `vf_music_08` | 1 | 0 | Music effect using built-in backing track `track_08`, with pitch shift |
| 2009 | `vf_music_09` | 1 | 0 | Music effect using built-in backing track `track_09` |
