/****************************************************************************
 * Platform Abstraction Layer (SDL driver)
 * Daryl Borth 2026
 * SdlFileSystemDriver.h
 ***************************************************************************/
#pragma once
#include <limits.h>
#include "../FileSystemDriver.h"
#include "SdlSmbDriver.h"

//! State tracker for one storage device slot.
//!\ingroup grp_sdl
struct SdlDeviceState
{
	int  id;                //!< Device enum value (DEVICE_SD, DEVICE_USB, ...)
	char name[20];          //!< human-readable base name, eg. "Home"
	char volumeLabel[16];   //!< the mount point's folder name for a drive, empty for Home
	char path[PATH_MAX];    //!< mount point with a trailing '/', "" whenever isMounted is false
	char stablePath[PATH_MAX]; //!< the same, never cleared on unmount (the last path this slot had)
	bool isPresent;         //!< found on the last poll
	bool isMounted;         //!< usable now. Linux mounts drives itself, so this is the same as isPresent
};

//! Linux storage. The operating system mounts every drive, so there is nothing to mount here: the
//! driver finds what is mounted and reports it.
//!
//! The SD slot is the user's home folder, which is where an app with no removable media keeps its
//! files: the demo's "libgui/..." folders and a log file land in it. It never goes away.
//!
//! The USB, USB2 and USB3 slots are removable drives. A drive is a mounted filesystem under
//! /run/media or /media (where udisks, the desktop and Steam's own SD card handling put them), and
//! is told from the system's own mounts by that. Up to three are exposed, in the order they were
//! attached; a slot is freed when its drive goes away and the next drive attached takes the first
//! free one. A card in the internal reader (mmcblk) is named "SD Card" and anything else "USB
//! Storage n". The label shown is the mount point's folder name, which udisks makes the volume's
//! label, or its UUID for a volume with none.
//!
//! With an app folder set (setAppFolder()), that folder on Home is not in the home folder itself:
//! "<app>/..." is found under $XDG_DATA_HOME (~/.local/share), and settings belong in
//! $XDG_CONFIG_HOME/<app> (~/.config). Removable drives keep "<app>/" at their root.
//!
//! Network shares are not handled here (see SdlSmbDriver).
//!\ingroup grp_sdl
class SdlFileSystemDriver : public FileSystemDriver
{
	public:
		//!Names the app's folder, which moves it to the XDG folders. Call before init()
		void setAppFolder(const char * folder) { appFolder = folder; }
		void init() override;
		void shutdown() override;
		const char * getBasePath(int device, const char * relative) const override;
		const char * getConfigFolder() const override { return configFolder; }
		int enumerateStorageDevices(StorageDevice outDevices[MAX_STORAGE_DEVICES]) override;
		MountResult mountStorageDevice(int deviceId) override;
		const char * mountResultMessage(int deviceId, MountResult result) override;
		void invalidateStorageDevice(int deviceId) override;
		void pollStorageDevices(int removedIds[MAX_STORAGE_DEVICES], int & outRemovedCount, bool & deviceListChanged) override;
		bool hasRemovableStorageDevices() const override { return true; }
		bool isDevicePresent(int deviceId) const override;
		const char * getDevicePrefix(int device) const override;
		const char * getMountPath(int device) const override;
		const int * getValidLoadDevices(int & outCount) const override;
		const int * getValidSaveDevices(int & outCount) const override;
		SmbDriver * getSmb() override { return &smbDriver; }
	private:
		static const int slotHome = 0;
		static const int slotUSB1 = 1;
		static const int usbSlotCount = 3;
		static const int slotCount = 1 + usbSlotCount;
		static const int kMaxDrives = 16;

		//! One removable filesystem found in the mount table
		struct Drive
		{
			char path[PATH_MAX];
			char label[16];
			bool isCard;
		};

		int  findDeviceIndex(int deviceId) const;
		//! Reads the mount table. \return the number of drives found
		int  scanDrives(Drive drives[kMaxDrives]) const;
		void releaseSlot(SdlDeviceState & slot);

		void initXdgFolders();

		const char *   appFolder = nullptr;
		char           dataHome[PATH_MAX] = "";      //!<XDG data folder, with a trailing '/'
		char           configFolder[PATH_MAX] = "";  //!<XDG config folder of the app
		SdlDeviceState devices[slotCount];
		SdlSmbDriver   smbDriver;
};
