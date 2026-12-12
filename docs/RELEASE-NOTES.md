# Release notes

## 1.0.2
**Fixes Cubase hanging when a project is closed.**
- The plugin's fonts and the knobs' glow image were kept until Windows unloaded the plugin, after the host had
  already shut down its graphics system; releasing them that late could hang the host on exit. They now belong to
  the plugin window and are released as soon as the last window closes.
- A preset change still waiting to be applied is cancelled cleanly when the plugin is removed.
- The sound is unchanged.

## 1.0.1
**Fixes Cubase freezing.**
- The window was too heavy to draw: every frame it repainted the whole tube area and the transport display, and
  turning any knob redrew the whole window several frames in a row (up to ~60 ms each, longer than the 33 ms between
  frames), so the host's UI thread got no break. Now the still parts are drawn once, the tube repaints only when its
  brightness visibly changes, and a normal frame costs 1-3 ms. Full redraws after a knob move happen at most about
  7 times a second, and if drawing is still slow on a machine the window lowers its own frame rate (30, 20 or 12 fps).
  It stops animating while hidden.
- Preset changes requested by the host from its audio thread are now applied on the UI thread, and the host
  re-sending the current preset after loading a project no longer resets your settings.
- The sound is unchanged.

## 1.0.0
First release.
- Tape chorus with one shared mechanical transport: wow (eccentric reel with wandering rate), flutter (capstan +
  pinch roller, scrape flutter), drift (servo hunting + guide jitter) and an optional tape-loop splice.
- 1-4 playback heads with real spacing (0.5-20 ms), each with its own gap loss, head bump and low cut (Head Wear).
- Tape saturation with pre/de-emphasis and self-erasure, crosstalk between tracks, stereo instability.
- Black-light tube that glows with the amount of effect applied; UV-reactive glow-in-the-dark knobs and lettering;
  live transport display; UV readout.
- 10 factory presets, resizable window, VST3 + Standalone for Windows, macOS (universal) and Linux.
- PDF user manual.
