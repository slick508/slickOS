using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;

namespace SlickOS
{
    public class DisplayInfo
    {
        public string Device;
        public string Name;
        public int Width;
        public int Height;
        public int CurrentHz;
        public int MaxHz;
    }

    public static class DisplayNative
    {
        [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
        struct DISPLAY_DEVICE
        {
            public int cb;
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string DeviceName;
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 128)] public string DeviceString;
            public int StateFlags;
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 128)] public string DeviceID;
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 128)] public string DeviceKey;
        }

        [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
        struct DEVMODE
        {
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string dmDeviceName;
            public short dmSpecVersion;
            public short dmDriverVersion;
            public short dmSize;
            public short dmDriverExtra;
            public int dmFields;
            public int dmPositionX;
            public int dmPositionY;
            public int dmDisplayOrientation;
            public int dmDisplayFixedOutput;
            public short dmColor;
            public short dmDuplex;
            public short dmYResolution;
            public short dmTTOption;
            public short dmCollate;
            [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string dmFormName;
            public short dmLogPixels;
            public int dmBitsPerPel;
            public int dmPelsWidth;
            public int dmPelsHeight;
            public int dmDisplayFlags;
            public int dmDisplayFrequency;
            public int dmICMMethod;
            public int dmICMIntent;
            public int dmMediaType;
            public int dmDitherType;
            public int dmReserved1;
            public int dmReserved2;
            public int dmPanningWidth;
            public int dmPanningHeight;
        }

        const int ENUM_CURRENT_SETTINGS = -1;
        const int DISPLAY_DEVICE_ATTACHED_TO_DESKTOP = 0x1;
        const int DM_INTERLACED = 0x2;
        const int DM_DISPLAYFREQUENCY = 0x400000;
        const int CDS_UPDATEREGISTRY = 0x1;
        const int CDS_TEST = 0x2;

        [DllImport("user32.dll", CharSet = CharSet.Unicode)]
        static extern bool EnumDisplayDevices(string lpDevice, int iDevNum, ref DISPLAY_DEVICE lpDisplayDevice, int dwFlags);
        [DllImport("user32.dll", CharSet = CharSet.Unicode)]
        static extern bool EnumDisplaySettings(string deviceName, int modeNum, ref DEVMODE devMode);
        [DllImport("user32.dll", CharSet = CharSet.Unicode)]
        static extern int ChangeDisplaySettingsEx(string deviceName, ref DEVMODE devMode, IntPtr hwnd, int flags, IntPtr param);

        static DEVMODE NewMode()
        {
            DEVMODE mode = new DEVMODE();
            mode.dmSize = (short)Marshal.SizeOf(typeof(DEVMODE));
            return mode;
        }

        public static DisplayInfo[] GetDisplays()
        {
            var result = new List<DisplayInfo>();
            for (int i = 0; ; i++)
            {
                var adapter = new DISPLAY_DEVICE();
                adapter.cb = Marshal.SizeOf(typeof(DISPLAY_DEVICE));
                if (!EnumDisplayDevices(null, i, ref adapter, 0)) break;
                if ((adapter.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP) == 0) continue;
                DEVMODE current = NewMode();
                if (!EnumDisplaySettings(adapter.DeviceName, ENUM_CURRENT_SETTINGS, ref current)) continue;
                int max = current.dmDisplayFrequency;
                for (int m = 0; ; m++)
                {
                    DEVMODE mode = NewMode();
                    if (!EnumDisplaySettings(adapter.DeviceName, m, ref mode)) break;
                    if (mode.dmPelsWidth != current.dmPelsWidth || mode.dmPelsHeight != current.dmPelsHeight) continue;
                    if (mode.dmBitsPerPel != current.dmBitsPerPel) continue;
                    if ((mode.dmDisplayFlags & DM_INTERLACED) != 0) continue;
                    if (mode.dmDisplayFrequency > max) max = mode.dmDisplayFrequency;
                }
                var monitor = new DISPLAY_DEVICE();
                monitor.cb = Marshal.SizeOf(typeof(DISPLAY_DEVICE));
                string name = adapter.DeviceString;
                if (EnumDisplayDevices(adapter.DeviceName, 0, ref monitor, 0) && !string.IsNullOrEmpty(monitor.DeviceString))
                    name = monitor.DeviceString;
                result.Add(new DisplayInfo
                {
                    Device = adapter.DeviceName,
                    Name = name,
                    Width = current.dmPelsWidth,
                    Height = current.dmPelsHeight,
                    CurrentHz = current.dmDisplayFrequency,
                    MaxHz = max
                });
            }
            return result.ToArray();
        }

        public static int SetRefreshRate(string device, int hz)
        {
            DEVMODE mode = NewMode();
            if (!EnumDisplaySettings(device, ENUM_CURRENT_SETTINGS, ref mode)) return -100;
            mode.dmDisplayFrequency = hz;
            mode.dmFields = DM_DISPLAYFREQUENCY;
            int test = ChangeDisplaySettingsEx(device, ref mode, IntPtr.Zero, CDS_TEST, IntPtr.Zero);
            if (test != 0) return test;
            return ChangeDisplaySettingsEx(device, ref mode, IntPtr.Zero, CDS_UPDATEREGISTRY, IntPtr.Zero);
        }
    }

    public static class MouseAndVisualNative
    {
        const uint SPIF_UPDATEINIFILE_SENDCHANGE = 0x3;
        const uint SPI_SETMOUSE = 0x0004;
        const uint SPI_SETDESKWALLPAPER = 0x0014;
        const uint SPI_SETFONTSMOOTHING = 0x004B;
        const uint SPI_SETFONTSMOOTHINGTYPE = 0x200B;
        const uint SPI_SETMOUSESPEED = 0x0071;
        const uint SPI_SETCURSORSHADOW = 0x101B;
        const uint SPI_SETDROPSHADOW = 0x1025;
        const uint SPI_SETDRAGFULLWINDOWS = 0x0025;
        const uint SPI_SETCLIENTAREAANIMATION = 0x1043;
        const int COLOR_DESKTOP = 1;

        [DllImport("user32.dll", EntryPoint = "SystemParametersInfoW", SetLastError = true)]
        static extern bool SpiInt(uint action, uint param, IntPtr value, uint flags);

        [DllImport("user32.dll", EntryPoint = "SystemParametersInfoW", SetLastError = true)]
        static extern bool SpiIntArray(uint action, uint param, int[] values, uint flags);

        [DllImport("user32.dll", EntryPoint = "SystemParametersInfoW", CharSet = CharSet.Unicode, SetLastError = true)]
        static extern bool SpiString(uint action, uint param, string value, uint flags);

        [DllImport("user32.dll", SetLastError = true)]
        static extern bool SetSysColors(int cElements, int[] lpaElements, int[] lpaRgbValues);

        public static void ApplyRawMouse()
        {
            SpiIntArray(SPI_SETMOUSE, 0, new int[] { 0, 0, 0 }, SPIF_UPDATEINIFILE_SENDCHANGE);
            SpiInt(SPI_SETMOUSESPEED, 0, new IntPtr(10), SPIF_UPDATEINIFILE_SENDCHANGE);
            SpiInt(SPI_SETCURSORSHADOW, 0, IntPtr.Zero, SPIF_UPDATEINIFILE_SENDCHANGE);
        }

        public static void ApplyCompetitiveVisuals()
        {
            SpiInt(SPI_SETFONTSMOOTHING, 1, IntPtr.Zero, SPIF_UPDATEINIFILE_SENDCHANGE);
            SpiInt(SPI_SETFONTSMOOTHINGTYPE, 0, new IntPtr(2), SPIF_UPDATEINIFILE_SENDCHANGE);
            uint[] disableActions = { 0x1043, 0x1003, 0x1005, 0x1007, 0x100F, 0x1013, 0x1015, 0x1017, 0x1019, SPI_SETCURSORSHADOW, SPI_SETDROPSHADOW, SPI_SETDRAGFULLWINDOWS };
            foreach (uint act in disableActions)
            {
                SpiInt(act, 0, IntPtr.Zero, SPIF_UPDATEINIFILE_SENDCHANGE);
            }
        }

        public static void SetSolidBlackWallpaper()
        {
            SetSysColors(1, new int[] { COLOR_DESKTOP }, new int[] { 0x000000 });
            SpiString(SPI_SETDESKWALLPAPER, 0, "", SPIF_UPDATEINIFILE_SENDCHANGE);
        }

        public static void SetWallpaperFile(string path)
        {
            SetSysColors(1, new int[] { COLOR_DESKTOP }, new int[] { 0x000000 });
            SpiString(SPI_SETDESKWALLPAPER, 0, path ?? "", SPIF_UPDATEINIFILE_SENDCHANGE);
        }
    }

    public sealed class TaskbarPin
    {
        public string Name, Path, AppId;
        public byte[] Id;
    }

    [ComImport, Guid("0DD79AE2-D156-45D4-9EEB-3B549769E940"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    internal interface IPinnedList3
    {
        [PreserveSig] int EnumObjects(out IEnumFullIdList list);
        [PreserveSig] int GetPinnableInfo();
        [PreserveSig] int IsPinnable();
        [PreserveSig] int Resolve();
        [PreserveSig] int LegacyModify();
        [PreserveSig] int GetChangeCount();
        [PreserveSig] int IsPinned(IntPtr item);
        [PreserveSig] int GetPinnedItem();
        [PreserveSig] int GetAppIDForPinnedItem(IntPtr item, out IntPtr appId);
        [PreserveSig] int ItemChangeNotify();
        [PreserveSig] int UpdateForRemovedItemsAsNecessary();
        [PreserveSig] int PinShellLink();
        [PreserveSig] int GetPinnedItemForAppID();
        [PreserveSig] int Modify(IntPtr unpin, IntPtr pin, int caller);
    }

    [ComImport, Guid("D0191542-7954-4908-BC06-B2360BBE45BA"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    internal interface IEnumFullIdList
    {
        [PreserveSig] int Next(uint count, out IntPtr item, out uint fetched);
        [PreserveSig] int Skip(uint count);
        [PreserveSig] int Reset();
        [PreserveSig] int Clone(out IEnumFullIdList copy);
    }

    public static class TaskbarNative
    {
        [DllImport("shell32.dll")] private static extern uint ILGetSize(IntPtr item);
        [DllImport("shell32.dll", CharSet = CharSet.Unicode)] private static extern int SHGetNameFromIDList(IntPtr item, uint type, out IntPtr text);
        [DllImport("shell32.dll", CharSet = CharSet.Unicode)] private static extern int SHParseDisplayName(string name, IntPtr pbc, out IntPtr pidl, uint sfgaoIn, out uint psfgaoOut);

        private static IPinnedList3 OpenPins()
        {
            return (IPinnedList3)Activator.CreateInstance(Type.GetTypeFromCLSID(new Guid("90AA3A4E-1CBA-4233-B8BB-535773D48449"), true));
        }

        private static string GetName(IntPtr item, uint type)
        {
            IntPtr text = IntPtr.Zero;
            try
            {
                if (SHGetNameFromIDList(item, type, out text) < 0 || text == IntPtr.Zero) return "";
                return Marshal.PtrToStringUni(text);
            }
            finally { if (text != IntPtr.Zero) Marshal.FreeCoTaskMem(text); }
        }

        public static TaskbarPin[] ListPins()
        {
            IPinnedList3 pins = OpenPins();
            IEnumFullIdList list = null;
            var result = new List<TaskbarPin>();
            try
            {
                Marshal.ThrowExceptionForHR(pins.EnumObjects(out list));
                while (true)
                {
                    IntPtr item = IntPtr.Zero;
                    uint fetched;
                    int hr = list.Next(1, out item, out fetched);
                    try
                    {
                        Marshal.ThrowExceptionForHR(hr);
                        if (fetched == 0 || item == IntPtr.Zero) break;
                        uint size = ILGetSize(item);
                        if (size < 2 || size > 1048576) continue;
                        var pin = new TaskbarPin
                        {
                            Name = GetName(item, 0),
                            Path = GetName(item, 0x80028000),
                            AppId = "",
                            Id = new byte[size]
                        };
                        Marshal.Copy(item, pin.Id, 0, (int)size);
                        IntPtr appId = IntPtr.Zero;
                        try
                        {
                            if (pins.GetAppIDForPinnedItem(item, out appId) >= 0 && appId != IntPtr.Zero)
                                pin.AppId = Marshal.PtrToStringUni(appId);
                        }
                        finally { if (appId != IntPtr.Zero) Marshal.FreeCoTaskMem(appId); }
                        result.Add(pin);
                    }
                    finally { if (item != IntPtr.Zero) Marshal.FreeCoTaskMem(item); }
                }
                return result.ToArray();
            }
            finally
            {
                if (list != null) Marshal.ReleaseComObject(list);
                Marshal.ReleaseComObject(pins);
            }
        }

        public static void UnpinId(byte[] id)
        {
            if (id == null || id.Length < 2) return;
            IPinnedList3 pins = OpenPins();
            IntPtr item = Marshal.AllocCoTaskMem(id.Length);
            try
            {
                Marshal.Copy(id, 0, item, id.Length);
                pins.Modify(item, IntPtr.Zero, 4);
            }
            finally
            {
                Marshal.FreeCoTaskMem(item);
                Marshal.ReleaseComObject(pins);
            }
        }

        public static void PinFile(string filePath)
        {
            if (string.IsNullOrEmpty(filePath)) return;
            IntPtr pidl = IntPtr.Zero;
            uint attrs;
            if (SHParseDisplayName(filePath, IntPtr.Zero, out pidl, 0, out attrs) != 0 || pidl == IntPtr.Zero) return;
            IPinnedList3 pins = OpenPins();
            try
            {
                pins.Modify(IntPtr.Zero, pidl, 4);
            }
            finally
            {
                Marshal.FreeCoTaskMem(pidl);
                Marshal.ReleaseComObject(pins);
            }
        }
    }
}
