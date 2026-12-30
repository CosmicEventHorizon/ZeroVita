# Hardware checks

The host relay test does not emulate Vita application or memory management.
Before releasing, run these checks on a Vita with unsafe homebrew enabled.
Use a separate device on the same ZeroTier network to exercise TCP port 1348.

1. Open ZeroVita after boot. Connect, authorize the displayed node if needed,
   and wait for the assigned address. Check the remote bridge over ZeroTier.
2. Return to LiveArea and close the interface. Check remote commands and a
   byte-for-byte file upload/download while the service runs alone.
3. Start an application requesting extra memory, without changing its request.
   Check actual kernel process IDs and running states for both applications;
   an AppMgr launch return value alone is insufficient.
4. Repeat commands and a file round trip after automatic reconnection, during
   the period when the extra-memory application is still running. Repeat the
   launch and recovery cycle. Let the test application complete normally.
5. Reopen ZeroVita after the other application exits. Disconnect, confirm that
   the service stays stopped, then connect again and repeat remote commands.
6. Reboot and confirm that no ZeroVita component starts until the app opens.
   Confirm the saved network and identity remain intact.
