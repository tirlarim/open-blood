// The device engine shared by the CLI, the XPC service, and the tests.
export module ob;

export import :core.application.FlashBackup;
export import :core.application.ServiceRequests;
export import :core.application.Status;
export import :core.commons.LittleEndian;
export import :core.diagnostics.HidTrace;
export import :core.device.ButtonAssignments;
export import :core.device.ButtonCatalog;
export import :core.device.ButtonSlots;
export import :core.device.ClickProgramming;
export import :core.device.Config;
export import :core.device.CpiProfile;
export import :core.device.DeviceCatalog;
export import :core.device.DeviceProfile;
export import :core.device.FirmwarePatches;
export import :core.device.FirmwareRecovery;
export import :core.device.HidDevice;
export import :core.device.KeyResponse;
export import :core.device.Lighting;
export import :core.device.ProfileRecord;
export import :core.device.ReportingRate;
export import :core.device.SensorCalibration;
export import :core.device.Sn8RecoveryConfig;
export import :core.device.WheelColor;
export import :error.BackupError;
export import :error.DeviceError;
export import :error.HidTraceError;
export import :error.RequestError;
export import :error.ServiceError;
export import :platform.DeviceCatalogResources;
export import :platform.FileRename;
export import :platform.LogLocation;
export import :platform.UsbDevices;
export import :platform.hidapi.HidConnection;
#if defined(__APPLE__)
export import :platform.macos.CFPtr;
export import :platform.macos.RegistryObject;
#elif defined(__linux__)
export import :platform.linux.UsbSysfs;
#elif defined(_WIN32)
export import :platform.windows.UsbLocation;
#endif
#if defined(_WIN32)
export import :platform.windows.DeviceLock;
#else
export import :platform.posix.DeviceLock;
export import :platform.posix.FileDescriptor;
#endif
