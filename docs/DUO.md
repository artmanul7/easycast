# EasyCast Duo on BananaOS

## Hardware and defaults

RG DS has two touch panels at 640×480. RG DS Plus has two 1024×768 panels with touch only on the lower one. Leave the dashboard below the game on Plus for touch controls. The on-game FPS counter and D-pad/analog swap start off in 0.3.3. These preferences stay as configured when updating. The dashboard shows FPS separately.

## Set up the second screen

Press **F** during a game to open the emulator menu, then go to **Settings → Duo**. You can also open Settings from the game library. Screen selection and brightness controls have moved here from Video.

| Option | How to use it |
| --- | --- |
| **Game screen (restart)** | Choose **Top** or **Bottom**. Save your progress first. Confirming closes the game, restarts EasyCast and opens the library on the selected screen. Cancel keeps the current layout. |
| **Second screen** | Enabled by default. Uncheck it to turn off the companion display. |
| **Display mode** | **Dashboard** shows the VMU and touch controls. **VMU only** enlarges the LCD, keeps a small border and hides the buttons. |
| **Use system game brightness** | Leave it on to use BananaOS brightness. Turn it off to set **Game brightness** independently. |
| **VMU brightness / Panel brightness** | Adjust the LCD and the surrounding dashboard separately. Both start on **System**. Move either slider all the way left to restore the system setting for that area. |
| **Fast Fwd** | **Toggle** is the default. Tap once to speed up and again to stop. In **Hold**, keep a finger on the button and release to stop. |
| **Theme** | **System (Auto)** reads the BananaOS theme and accent at launch. You can also choose **Classic Dark** or **Classic Light**. |

**RG DS** has two touchscreens. On **RG DS Plus**, only the bottom screen supports touch. Keep the game on top for touch controls below. If you prefer playing on the bottom, try **VMU only** on top and use the physical buttons for the menu.

## Using the dashboard

- Tap the arrows under the LCD to cycle through VMUs. The Pallas’s cat and **WAITING FOR VMU** stay visible until the game sends an LCD image. Some games only send one at certain moments.
- Pause or resume, mute or restore sound, take a screenshot, or open the menu. A highlighted **UNMUTE** means sound is off. **FAST FWD** lights up while active. Fast-forward mutes game audio and skips alternate screen draws. Speed depends on the game.
- Select a slot with the arrows next to **SLOT**. Tap **SAVE** once for an empty slot. To overwrite or load, check the slot number and tap **TAP AGAIN** within 2.4 seconds. Both screens show progress and the result. This release also improves save-state loading.
- The dashboard shows the game title, FPS, clock, battery level and charging status. EasyCast checks the charging state once a second while the dashboard is visible.

## Controls and typing

- Scroll past the first page of the library with the D-pad. The stick and touchscreen still work.
- **Settings → Controls → Nintendo-style menu buttons** swaps confirm and cancel in menus only. Dreamcast controls remain the default. On the handheld, **B** (bottom) confirms and **A** (right) goes back by default. Pressing Back in Settings saves changes like **Done**. Close any open list or editor first.
- See **Settings → Controls → Hotkeys (current bindings)** for your shortcuts. Hold **Select** and press **F** to exit, or **Up / Down** to change game brightness.
- For RetroAchievements, open **Settings → General**, turn on **Enable RetroAchievements** and select **Username** or **Password**. The built-in keyboard works with touch or the D-pad, including when the second screen is off. Use **#+=** for symbols such as `%`. Passwords are masked.
