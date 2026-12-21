# SwitchSD Mark 1.4.1 · Benchmark and Lite

R3 E16xxx codes are shown as unverified on the SD history page. Stop testing, note the code and reboot normally. Legacy E16 remains supported.

Run SwitchSD Mark in hbmenu for the graphical interface or SwitchSD Mark Lite for the console version. Both support touch, controllers and the same saved results. The benchmark runs without a custom driver. A compatible S166 driver is required to confirm the current SD mode.

## Progress

The elapsed timer continues to update while storage requests are pending. The percentage can pause during a slow request. The app indicates when it is flushing writes, checking the SD mode, cleaning up or saving history. Press B to request a stop, then wait for outstanding operations and cleanup. Once saving starts, the benchmark is complete. If history cannot be saved, the results remain on screen and can be captured with ZL.

## Screenshots

On the benchmark or history page, press ZL or tap the ZL button at the bottom. Mark and Lite show the filename after a successful save. Screenshots are disabled during write confirmation, testing and cleanup to avoid affecting the results.

The app creates `/switch/SwitchSD-Mark/screenshots/` on the SD card on first use. It always writes 1280 × 720 PNGs there, even when eMMC is selected. Filenames include the timestamp, SD or eMMC, Mark or History, and a sequence number to avoid overwriting images. If an error code appears, check free space and write access on the SD card.

## Internal eMMC

Merge the switch folder into the root of your SD card. Launch either edition in hbmenu. The default target is microSD. Tap the storage button at the top right or press ZR to switch to eMMC USER. Both targets use the same file sizes, queue depths and test rows.

Use Atmosphère sysMMC with permission to open the USER filesystem. The app checks the active mapping at selection and again before the test. It blocks the run on emuMMC (0xD006), unknown mapping or a permission error. It cannot switch systems for you. The check uses the [Atmosphère Daybreak configuration item](https://github.com/Atmosphere-NX/Atmosphere/blob/master/troposphere/daybreak/source/ui.cpp) and the [libnx filesystem API](https://github.com/switchbrew/libnx/blob/master/nx/include/switch/services/fs.h).

Back up important data first. Check the eMMC USER prompt before confirming. Every mode writes data, including Read only. The benchmark creates one exclusive temporary file named /SSBM followed by 16 hexadecimal digits and .tmp in USER. Keep at least 1 GiB free beyond the test file. Never power off during a run. If interrupted, the file may remain. Record the exact filename and code if cleanup fails. The test measures filesystem throughput, including system overhead.

With eMMC selected, press Minus for the latest 32 internal results, stored on SD in /switch/SwitchSD-Mark/history-emmc-v1.bin. Press X to reload. This history is also available when eMMC testing is blocked.

## Run a test

- Tap SEQ (sequential) or RND (random) to select rows. Tap or swipe a setting to change it. With a controller, move with the D-pad, press A to change a value or select a row, L/R to adjust and Y to toggle all.
- Choose a 16–2048 MiB file and 1, 2, 3 or 5 passes. Each row has a 4–1024 KiB block size and software queue depth of 1, 2, 4 or 8. The observed peak counts concurrent software requests.
- Press X to review the planned writes, then A to confirm. Start with just SEQ 1 MiB Q1 at 64 MiB for a short run. Use a backed-up card. Read only still creates and writes a temporary file once before timing. Read + Write writes before reading on each pass. Write timing includes flushing. For microSD leave at least 64 MiB free beyond the test file.
- Avoid sleep, SD mode changes and card removal during a run. Press B to request cancellation and wait for cleanup. Press + to exit when idle. A cache warning means reported read speed may be inflated.
- For a cleanup error, check the temporary path shown on screen. Error 0xD001 means insufficient space, 0xD002 buffer allocation failed, 0xD003 incomplete I/O, 0xD004 timing error and 0xD005 no test selected.

## microSD history

Tap History or press Minus. Swipe or press L/R to browse, X to refresh the current SD mode, B to go back. Up to 32 completed runs are kept in /switch/SwitchSD-Mark/history-v1.bin. The current mode is polled every two seconds using /S166.INI. The saved modes are sampled before and after each run. Matching endpoints cannot rule out a change in between. A missing or stale response leaves the mode unconfirmed. The benchmark never requests an SD mode change.

The graphical interface and Chinese Lite use glyphs from Noto Sans SC. See OFL.txt. Host simulations and build checks have been run. On-device operation is unverified.
