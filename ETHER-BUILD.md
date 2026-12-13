# ETHER 1.8

This build keeps the ETHER 1.7.3 Strings and Solo code, presets, MIDI, saving and update loader. It omits generated intermediate drum and oscillator WAV exports and the unused inherited icon bitmap atlas, the legacy drum kit tables and exporters, and the groovebox sample cache. The Clipper synthesized SAMPLE/GRAIN sources remain in the binary for compatibility with the inherited engine table. They are credited separately in fmhub.json.

See BUILDING.md for the toolchain and the JieLi SDK. From the extracted source tree, run `python3 build-ether.py --sdk /path/to/sdk` with the toolchain configured. The script uses the included generated headers and the FM-1_911, 14-voice configuration.

The maker tested ETHER 1.8 on a physical FM-1 and successfully switched back to Sillage or Skiff and reinstalled ETHER.
