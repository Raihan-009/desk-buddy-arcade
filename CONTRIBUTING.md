# Contributing

Bug reports, fixes and new games are welcome.

1. Fork the repository and create a branch.
2. Make your change and check that it builds with `pio run` or the PlatformIO **Build** button. Check both ways: without `src/secrets.h` (games only), and with it (copy `src/secrets.example.h` to `src/secrets.h`; the template values are enough to compile).
3. Test on real hardware if you can. In the pull request, say what you tested and on which board, displays and touch pad.
4. If you change wiring, pins, controls or settings, update the README too.

## Writing a game

Read [Adding a game](README.md#adding-a-game) first. Some things that keep a game playable on this hardware:

- **One input.** Only tap and hold exist. A hold of 1.3 seconds returns to the menu, so do not use long holds in the game itself.
- **Be forgiving with timing.** The touch pad reacts later than a button. Make hit boxes smaller than the drawings, and accept a tap slightly early or late.
- **Use `dt`.** Move things by speed × `dt`, never by a fixed amount per frame, so the game plays the same at any frame rate.
- **Keep most of the screen still.** Only changed 16 × 16 tiles are sent to the TFT. A background that changes everywhere on every frame will be slow.
- **Draw into `cv` only.** Do not call `tft` from a game. `main.cpp` sends the picture. (Spotify mode is the exception: it has no picture buffer and draws on `tft` directly.)
- **Share with care between cores.** `drawOled()` runs on the other core. Mark anything it reads as `volatile`, and only read it there.
- **Save the best score** in your own `Preferences` namespace, and only when it changes.
- **Put settings at the top** of the file under "difficulty", as the other games do.

## Keep secrets out

- Never commit `src/secrets.h` or put real values in `src/secrets.example.h`.
- Do not share compiled firmware (`.bin`, `.elf`). With Spotify set up, your Wi-Fi password and Spotify credentials are inside it.
- Remove your network name, IP address and tokens from serial logs and photos before posting them in an issue.
