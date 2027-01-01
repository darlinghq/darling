# PipeWire backend tests

Tests of the optional PipeWire camera, screen capture and audio backends against a private PipeWire session.

`session.sh start <dir>` starts the session (own session bus, PipeWire, WirePlumber without hardware monitors, a
null sink, a video test source with the Camera role, a headless KWin with `--no-lockscreen`, the desktop portal
with its KDE backend and a fullscreen test pattern: four quadrants red, green, blue and white, plus a blinking
square so that the compositor keeps producing frames). `session.sh stop <dir>` ends it. It prints the environment
the guest programs need. `session.sh start <dir> native` starts only the bus, PipeWire, WirePlumber and the null
sink (a host without `pipewire-pulse`); `session.sh restart-audio <dir>` restarts the audio servers. The audio
programs are meant to be built and run for x86_64, i386 and ppc. Run the guest with `darling shell env <that environment> <program>`.

The guest programs are built with `guest-cc.sh` (see darling-skills, darling-guest-testing):

| Program | Checks |
|---|---|
| `avcapture_camera.m expect-cameras` | the camera is listed with formats and a video data output gets frames of the negotiated size |
| `avcapture_camera.m expect-none` | without PipeWire no camera is listed |
| `screen_capture.m expect-image` / `expect-none` | `CGDisplayCreateImage` returns an image of the display size with non-uniform content / returns NULL |
| `screen_pattern.m avc` / `sck` | AVCaptureScreenInput / ScreenCaptureKit deliver BGRA frames whose quadrant centres have the colours of the pattern (`sck` is x86_64 only) |
| `screen_pattern.m avc-crop` / `sck-crop` | the crop rectangle / source rectangle and the output size select one quadrant (blue / green) of the pattern at half scale |
| `screen_no_daemon.m` | without a portal or PipeWire server, a CGDisplayStream fails to start, `startRunning` returns and an SCStream start completes with an error, each within a fraction of a second (run it with `XDG_RUNTIME_DIR` pointing at an empty directory) |
| `screen_capture_callbacks.c` (run by `screen_capture_callbacks.py`, which stands in for the portal; needs only `session.sh start <dir> native`) | the callbacks of a screen capture stream have a macOS thread of their own, and many streams opened one after the other, waited for with a condition variable, each deliver a frame. Link it with `libdarling_pipewire_client.a`, `libdarling_dbus_loader.a`, `libpipewire.dylib` and `libdarling-pwclient.dylib` of the build |
| `hal_play.c` | the HAL output device calls the IOProc at the real-time rate, reports a latency of a few thousand frames at most, and stops cleanly |
| `hal_blocks.c` | with a 441-frame block, every IOProc call has that many frames, at the real-time rate, the output sample time advances by one block per call and the output host time never goes back, also when the server asks for several blocks per cycle |
| `hal_latency.c` (run by `hal_latency.sh`) | while playing with an IO size of 1024 frames, after the device is set to mono (which keeps that size), and with 256 and 1024 frames, the null sink runs at a quantum of that many frames, the clicks in the recording of the sink arrive earlier with 256 than with 1024, and the sound is not interrupted on the way back to 1024 |
| `hal_ioproc_calls.c` | HAL calls, listeners and `AudioDeviceStop` from inside an IOProc, `AudioOutputUnitStop` from a render callback, and `AudioDeviceStop` from another thread while the IOProc asks for a property; each in a process of its own: no callback runs after a stop, and only the last of these hangs today (a known fault: `AudioDeviceStop` holds a lock that the property takes) |
| `hal_device_list.c <sink name> <channels>` (run by `hal_device_list.sh`) | every server sink/source is a HAL device with the node real channel count (read from the node info: the registry does not list it); the named sink is the default output (read from the default metadata) and its UID translates back to the device |
| `hal_hotplug.c` (run by `hal_hotplug.sh`) | a sink created, made the default and removed while the program runs: the device list, the default output and system output and the removed device's `kAudioDevicePropertyDeviceIsAlive` are reported to listeners; the removed device cannot be started and a sink added again is a new device |
| `hal_set_default.c` (run by `hal_set_default.sh`) | setting the default output, system output and input device changes the configured defaults of the server, is in effect on return and is reported; wrong IDs, directions and sizes are rejected |
| `hal_restart.c` (run by `hal_restart.sh`) | a restart of the servers, with connections closed unanswered in between (`dying_server.py`): devices are reported dead, running IO stops, the new devices play and volume listeners work |
| `hal_short_thread.c` (run by `hal_restart.sh`) | playing and volume listeners go on after the thread that started them has ended; `hal_short_thread playback` with `PIPEWIRE_REMOTE=none` checks playing with the PulseAudio backend |
| `stream_identity.sh` (runs copies of `hal_play`) | the streams carry the name and bundle identifier of the program, so a mute the session manager remembers for one program does not reach another; with `pulse` for the PulseAudio backend |
| `hal_volume.c` | the default output device reports and sets the volume and mute of the default sink of the server, and its property listeners fire when they are changed from outside (`wpctl`) |
| `nssound_play.m` (run by `nssound_run.sh`) | `NSSound` plays through the HAL: the delegate hears YES on the main thread when a sound ends and NO when it is stopped, pause/resume/stop/loops/`currentTime` behave, AIFF and CAF files play, and `nssound_level.py` checks on the recording of the null sink that two tones come out at the level of the sound times its `volume`. `NSSOUND_BACKEND=pulse` makes the guest use the pulse backend of the HAL (through PipeWire's pulse server) instead of the native PipeWire one. It starts the session with `session.sh start <dir> audio`, which leaves out the compositor, the portal and the test pattern |

Run `hal_blocks` at server quanta of 1024 and 2048 frames: in the environment of the private session, run
`pw-metadata -n settings 0 clock.force-quantum 1024` (then `2048`) before it and
`pw-metadata -n settings 0 clock.force-quantum 0` afterwards.

`afplay <wav>` must play to the null sink and exit when the file ends (it sleeps for the reported output
latency before it exits, so a wrong latency shows as a long delay).

The portal asks for the user's consent. `consent.py <dir> [seconds]` accepts the KDE screen-sharing dialog
through AT-SPI; `session.sh start` enables accessibility on the private bus for it. Alternatively,
`keys.sh <dir> <delay> <count> <kwin-keys>` presses Return on the private KWin (the injector is
`tests/kwin-keys.c` of darling-cocotron, built as its header says) and refuses to send anything to a KWin that
was not started with `--no-lockscreen`. Never point either helper at a real session.
