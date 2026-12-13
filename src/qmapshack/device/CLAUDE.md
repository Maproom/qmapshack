## Architecture: MTP devices

`CDeviceGarminMtp` works only through the abstract `IDeviceAccess`. New device support goes into the OS-specific device watcher and an `IDeviceAccess` subclass only;
growing `IDeviceAccess` or touching `CDeviceGarminMtp`/`IDevice`/the workspace needs a real
blocker. `IDeviceAccess` is synchronous by design. `CDeviceAccessKMtp::waitForCopyOperation()`
keeps the GUI repainting through a transfer by spinning a nested `QEventLoop` inside the
synchronous call, so a backend with a worker thread gets a responsive GUI without an async API.
The project loader calls `listFilesOnStorage()` from a `CThread` and `readFileFromStorage()` on
the GUI thread (`BlockingQueuedConnection`). Each storage of a device is its own workspace device,
so a memory card shows next to the internal storage; a storage without `GarminDevice.xml` falls
back to the fixed paths in `CDeviceGarminMtp::setup()`.

**Nothing writes an item change back to a device.** So the workspace menus, on-map buttons and map
selection disable item changes on `isOnDevice()`, and a track converted from one goes to a workspace
project; only a whole project can be removed.

**Stopping an MTP load thread:** `IDevice::stopLoading()` cancels each load thread with a 100 ms
deadline (`CThread::cancel(receiver, deadline)`) and returns false while a call into the device is
on the GUI stack or a thread has not ended (`setProgress()` needs `mutexItems`); `removeDevice()`
and the Archive's collapse retry later. Code that enters a nested loop (KMtp transfer, LibMtp call,
dialog, `processEvents()`) and then calls into a device or its project holds an
`IDevice::CRunningCall` from before the loop. Only the destructors wait without a limit;
`CDeviceGarmin`/`CDeviceGarminArchive` still use the 5 s `cancel()`.

### macOS: `CDeviceAccessLibMtp`

libmtp is required on macOS. One worker thread per USB device (`Connection`) owns the libmtp
session and serves every storage's `CDeviceAccessLibMtp`; each call waits behind a nested loop.

- **Devices are found through libusb hotplug, never by `LIBMTP_Detect_Raw_Devices()`.** That scan
  opens every USB device missing from libmtp's device table and sends vendor requests to some of
  them. `CUsbWorker` registers a hotplug callback filtered on Garmin's vendor id (it also reports
  devices already connected), and `CDeviceAccessLibMtp::openDevice()` takes the flags from libmtp's
  table or probes that one device with `LIBMTP_Check_Specific_Device()`, on the worker thread. The
  GUI thread never calls libmtp. libusb's bus number and device address are what libmtp's raw device
  wants.
- **The watcher reconciles, it does not react.** Hotplug only edits `pluggedMtpDevices`;
  `slotUpdateMtp()` then removes what is open but no longer plugged and opens at most one plugged
  device per pass. Every open and removal runs local event loops that can re-enter it, so a nested
  call only sets `updateMtpAgain` and the outer call runs another pass; the timer is set once, at
  the end. A serial per arrival tells a device replugged at the same address from the earlier one.
- **A new device is opened 3 s after it appears.** A booting device can show up on USB briefly and
  leave again; the delay keeps such a device from being opened. Any failed open —
  not MTP yet, no storage yet, a failed listing, held by Garmin Express or OpenMTP — is retried
  2.5, 5, 10, 20 and 40 s later, then given up until the device is plugged in again. A device
  without `GarminDevice.xml` is dropped at once.
- **libmtp is not thread safe, so every libmtp call holds one process-wide mutex.** Consequence:
  destroying a `Connection` blocks the GUI until another device's running transfer ends.
- **A device must not be deleted while a call to it runs**, since the call waits in local event
  loops, its failure message boxes included. Each public call holds `CBusy` on its connection's
  counter, and the watcher postpones removing a device whose `isBusy()` is true.
- **A quit aborts every running transfer.** `aboutToQuit` comes before any event loop ends and sets
  the process-wide `quitting`; every connection's progress callback then aborts, and the object an
  aborted upload created is deleted. Process-wide because nested device calls wait on each other's
  libmtp lock, and the loader thread's loops do not end on a quit. `run()` posts the loop's quit
  before it releases the semaphore.
- **Transfers go straight through the caller's file descriptor**, as `CDeviceAccessKMtp` does. Nothing
  is read back.
- **An upload never deletes a file.** "Send to Devices" of a project the device already has goes
  through `IDevice::updateProject()`, which removes the device's copy first, so a name still taken
  belongs to another project: `simplifiedName()` drops every character outside `[A-Za-z0-9_]`, and
  "Tour 1" and "Tour-1" both become `Tour1.gpx`. The upload refuses it.
- **Object ids come from remembered folder listings.** A lookup walks the path down from the Garmin
  folder, taking ancestors from memory. Listing a folder, sending and removing fetch the folder
  concerned; reading reuses it. A lookup that fails
  forgets every listing and is walked once more from the device, and nothing below `retryLookup()`
  retries; a failed read forgets them too. Forgetting must reach the ancestors: a folder made anew
  keeps its stale id in its parent's listing.
  `LIBMTP_Get_Files_And_Folders()` returns no files for an empty folder and for a failure alike,
  so `entries()` tells them apart by the error stack.
- `LIBMTP_Open_Raw_Device_Uncached()` already calls `LIBMTP_Get_Storage()` and fails only on -1;
  1 means storage ids without properties and is a working device.
- Homebrew Qt ships D-Bus, so a macOS build also compiles the Linux D-Bus device sources.
