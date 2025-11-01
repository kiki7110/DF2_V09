//using DocumentFormat.OpenXml.Wordprocessing;
using DocumentFormat.OpenXml.Presentation;
using DocumentFormat.OpenXml.Spreadsheet;
using FrondScope;
using System;
using System.Collections.Generic;
using System.Configuration;
using System.Linq;
using System.Runtime.InteropServices;
using System.Runtime.Intrinsics;
using System.Text;
using System.Threading.Tasks;
using System.Windows.Documents;
using static FrondScope.short2_t;
using static System.Runtime.InteropServices.JavaScript.JSType;
using static System.Windows.Forms.VisualStyles.VisualStyleElement;

namespace FrondScope
{
  public struct const_t
  {
    public static readonly int MAX_MATCH_SIZE = 20;
  }
  [Serializable]
  [StructLayout(LayoutKind.Sequential)]
  public struct short2_t
  {
    public short x;
    public short y;
    public short2_t(short v1, short v2) : this()
    {
      this.x = v1;
      this.y = v2;
    }
    public short2_t(short2_t src) : this()
    {
      this.x = src.x;
      this.y = src.y;
    }
    [Serializable]
    public struct int2_t
    {
      public int x;
      public int y;
      public int2_t(int v1, int v2) : this()
      {
        this.x = v1;
        this.y = v2;
      }
      public int2_t(int2_t src) : this()
      {
        this.x = src.x;
        this.y = src.y;
      }
    }
  }

  [Serializable]
  [StructLayout(LayoutKind.Sequential)]
  public struct ushort2_t
  {
    public ushort x;  // LSB - index
    public ushort y;  // MSB - value

    public ushort2_t()
    {
      this.x = 
      this.y = 0;
    }

    public ushort2_t(ushort v1, ushort v2) : this()
    {
      this.x = v1;
      this.y = v2;
    }
    public ushort2_t(ushort2_t src) : this()
    {
      this.x = src.x;
      this.y = src.y;
    }
  }

  [Serializable]
  [StructLayout (LayoutKind.Sequential)]
  public struct float2_t
  {
    public float x;
    public float y;
    public float2_t(float a, float b) { x = a; y = b; }
    public float2_t(float2_t src)
    {
      x = src.x;
      y = src.y;
    }
  }


  // will be passed to C++ as pointer, or ref
  // CppFunc(ref Parameter param);
  [StructLayout(LayoutKind.Explicit)]
  public class Parameters
  {
    [FieldOffset(0)]  public float adcKHz;
    [FieldOffset(4)]  public Int32 hiResEnable;
    [FieldOffset(8)]  public UInt16 initLevelCh0_x;
    [FieldOffset(10)] public UInt16 initLevelCh0_y;
    [FieldOffset(12)] public UInt16 initLevelCh1_x;
    [FieldOffset(14)] public UInt16 initLevelCh1_y;
    [FieldOffset(16)] public Int16 Thresh_0_1;
    [FieldOffset(18)] public Int16 Thresh_1_0;
    [FieldOffset(20)] public Int32 errorCorrect;

    [FieldOffset(24)] public float minMove_mm;
    [FieldOffset(28)] public UInt32 swapBarcode;
    [FieldOffset(32)] public UInt32 Developer;
    [FieldOffset(36)] public int NewParam;

    public Parameters()
    {
      adcKHz = 10; // Settings.Default.adcKHz;    // common
      // clean parameters 

      initLevelCh0_x = Settings.Default.initLevelCh0_0;
      initLevelCh0_y = Settings.Default.initLevelCh0_1;
      initLevelCh1_x = Settings.Default.initLevelCh1_0;
      initLevelCh1_y = Settings.Default.initLevelCh1_1;

      Thresh_0_1 = Settings.Default.Thresh_0_1;
      Thresh_1_0 = Settings.Default.Thresh_1_0;
      errorCorrect = Settings.Default.errorCorrect;
      
      // detection parameters
      hiResEnable = Settings.Default.hiResEnable;
      // application
      minMove_mm = Settings.Default.MinMove_mm;
      Developer = Settings.Default.Developer;
      NewParam = 1;
    }
  }

  [StructLayout(LayoutKind.Explicit)]
  public struct param_t
  {
    [FieldOffset(0)] public float adcFs_KHz;
    [FieldOffset(4)] public Int32 adcThreshold_0_1;
    [FieldOffset(8)] public Int32 adcThreshold_1_0;
    [FieldOffset(12)] public Int32 hiResEnable;
    [FieldOffset(16)] public Int32 nBarcode1;
    [FieldOffset(20)] public Int32 nBarcode2;

    [FieldOffset(24)] public Int32 nCodeSequence;
    [FieldOffset(28)] public Int32 nCodeOut;
    [FieldOffset(32)] public Int32 nmatch;
    [FieldOffset(36)] public float ratioThres;
    [FieldOffset(40)] public Int32 errorCorrect;
    [FieldOffset(44)] public Int32 nLock;
    [FieldOffset(48)] public Int32 relOffset;
  }

  [StructLayout(LayoutKind.Explicit)]
  public struct cleanParam_t
  {
    [FieldOffset(0)] public float Qadc;         // input
    [FieldOffset(4)] public float adcFs_KHz;    // input
    [FieldOffset(8)] public float tmedian_ms;   // input, 0 disables
    [FieldOffset(12)] public float tfilter_ms;   // input, 0 disables
    [FieldOffset(16)] public UInt16 initLevelCh0_L;   // channel 0 initial level, [low high]
    [FieldOffset(18)] public UInt16 initLevelCh0_H;   // channel 0 initial level, [low high]
    [FieldOffset(20)] public UInt16 initLevelCh1_L;   // channel 0 initial level, [low high]
    [FieldOffset(22)] public UInt16 initLevelCh1_H;   // channel 0 initial level, [low high]
    [FieldOffset(24)] public float levelIirCoef;
    [FieldOffset(28)] public float levelClipFactor;
  }

  [Serializable]
  [StructLayout(LayoutKind.Sequential)]
  public struct DataHeader
  {
    public float Spacing;
    public UInt16 ADCFreqKHz;
    public UInt16 Ch0ThreshL;
    public UInt16 Ch0ThreshH;
    public UInt16 Ch1ThreshL;
    public UInt16 Ch1ThreshH;

    public byte[] GetBytes()
    {
      return TypeUtil< DataHeader>.StructureToByteArray(this);
    }
    //public static byte[] ToByteArray(DataHeader obj)
    //{
    //  int len = Marshal.SizeOf(obj);

    //  byte[] arr = new byte[len];

    //  IntPtr ptr = Marshal.AllocHGlobal(len);

    //  Marshal.StructureToPtr(obj, ptr, true);

    //  Marshal.Copy(ptr, arr, 0, len);

    //  Marshal.FreeHGlobal(ptr);

    //  return arr;
    //}
  };

  #region communication data structures 

  public enum channel_e : byte { CHANNEL_0 = 0, CHANNEL_1 = 1 }

  [StructLayout(LayoutKind.Explicit)]
  public struct ChnCurrent
  {
    [FieldOffset(0)] public UInt16 current;    
    [FieldOffset(2)] public channel_e chn;

    public ChnCurrent(channel_e c, UInt16 v) 
    {
      current = v; chn = c;
    }
  }
  [StructLayout(LayoutKind.Explicit)]
  public struct ChnGain
  {
    [FieldOffset(0)] public UInt16 gain;
    [FieldOffset(2)] public channel_e chn;
    public ChnGain(channel_e c, UInt16 v)
    {
      gain = v; chn = c;
    }
  }
  [StructLayout(LayoutKind.Explicit)]
  public struct ChnOffset
  {
    [FieldOffset(0)] public byte offset;
    [FieldOffset(1)] public channel_e chn;
    public ChnOffset(channel_e c, byte v)
    {
      offset = v; chn = c;
    }
  }
  [StructLayout(LayoutKind.Explicit)]
  public struct ChnPga
  {
    [FieldOffset(0)] public byte pga;
    [FieldOffset(1)] public channel_e chn;
    public ChnPga(channel_e c, byte v)
    {
      pga = v; chn = c;
    }
  }

  [StructLayout(LayoutKind.Explicit)]
  public struct TestParam
  {
    [FieldOffset(0)] public UInt32 time;    // unit 10 ms
    [FieldOffset(4)] public UInt16 current1;
    [FieldOffset(6)] public UInt16 current2;
    [FieldOffset(8)] public UInt16 gain1;
    [FieldOffset(10)] public UInt16 gain2;
    [FieldOffset(12)] public byte offset1;
    [FieldOffset(13)] public byte offset2;

    // For calibration data acquisition
    public TestParam()
    {
      time = 0;
      current1 = current2 = 0;
      gain1 = gain2 = 0;
      offset1 = offset2 = 0;
    }
  }

  [StructLayout(LayoutKind.Explicit)]
  public struct TestHeader
  {
    [FieldOffset(0)] public UInt32 time;    // unit 10 ms
    [FieldOffset(4)] public UInt16 current1;
    [FieldOffset(6)] public UInt16 current2;
    [FieldOffset(8)] public UInt16 gain1;
    [FieldOffset(10)] public UInt16 gain2;
    [FieldOffset(12)] public byte offset1;
    [FieldOffset(13)] public byte offset2;
    [FieldOffset(14)] public UInt16 sampleRateKHz;

    // For calibration data acquisition
    public TestHeader(TestParam param, UInt16 Khz)
    {
      time = param.time;
      current1 = param.current1;
      current2 = param.current2;
      gain1 = param.gain1;
      gain2 = param.gain2;
      offset1 = param.offset1;
      offset2 = param.offset2;
      sampleRateKHz = Khz;
    }
    public static byte[] ToByteArray(TestHeader obj)
    {
      int len = Marshal.SizeOf(obj);

      byte[] arr = new byte[len];

      IntPtr ptr = Marshal.AllocHGlobal(len);

      Marshal.StructureToPtr(obj, ptr, true);

      Marshal.Copy(ptr, arr, 0, len);
      Marshal.FreeHGlobal(ptr);
      return arr;
    }

  }

  // Auto calibration settings
  [StructLayout(LayoutKind.Explicit)]
  public struct CalParam
  {
    [FieldOffset(0)] public float nominalLaserScaleFactor;
    [FieldOffset(4)] public float nominalOutputOffset;
    [FieldOffset(8)] public float nominalOffsetScaleFactor;
    [FieldOffset(12)] public float initLaserProg;
    [FieldOffset(16)] public float initOffsetProg;
    [FieldOffset(20)] public float initTargetDark;
    [FieldOffset(24)] public float initTargetBright;
    [FieldOffset(28)] public float finalTargetDark;
    [FieldOffset(32)] public float finalTargetBright;
    [FieldOffset(36)] public float minLaserProg;
    [FieldOffset(40)] public float maxLaserProg;
    [FieldOffset(44)] public float minOffsetProg;
    [FieldOffset(48)] public float maxOffsetProg;

    // For calibration data acquisition
    public CalParam()
    {
      nominalLaserScaleFactor = 10;
      nominalOutputOffset = 300;
      nominalOffsetScaleFactor = -7;
      initLaserProg = 1;
      initOffsetProg = 0;
      initTargetDark = 100;
      initTargetBright = 500;
      finalTargetDark = -200;
      finalTargetBright = 1000;
      minLaserProg = 0;
      maxLaserProg = 1023;
      minOffsetProg = 0;
      maxOffsetProg = 255;
    }

    //public String toString()
    //{
    //  String s = String.Format("{0:0.##} {1:0.##} {2:0.##} {3:0.00} {4:0.##} {5:0.##} {6:0.##} {7:0.##} {8:0.##} {9:0.##} {10:0.##} {11:0.##} {12:0.##}",
    //    nominalLaserScaleFactor, nominalOutputOffset, nominalOffsetScaleFactor, initLaserProg, initOffsetProg, initTargetDark, initTargetBright,
    //    finalTargetDark, finalTargetBright, minLaserProg, maxLaserProg, minOffsetProg, maxOffsetProg);
    //  return s;

    //}
    //public static byte[] getBytes(CalParam param)
    //{
    //  int size = Marshal.SizeOf<CalParam>(param);
    //  byte[] arr = new byte[size];

    //  IntPtr ptr = IntPtr.Zero;
    //  try
    //  {
    //    ptr = Marshal.AllocHGlobal(size);
    //    Marshal.StructureToPtr(param, ptr, true);
    //    Marshal.Copy(ptr, arr, 0, size);
    //  }
    //  finally
    //  {
    //    Marshal.FreeHGlobal(ptr);
    //  }
    //  return arr;
    //}
  }

  [StructLayout(LayoutKind.Explicit)]
  public struct CalResult
  {
    [FieldOffset(0)]  public UInt16 Stx; // 0xa5a5
    [FieldOffset(2)]  public byte iter;
    [FieldOffset(3)]  public byte flags;
    [FieldOffset(4)]  public float current0;
    [FieldOffset(8)]  public float offset0;
    [FieldOffset(12)] public float current1;
    [FieldOffset(16)] public float offset1;
    [FieldOffset(20)] public float dark0;
    [FieldOffset(24)] public float bright0;
    [FieldOffset(28)] public float dark1;
    [FieldOffset(32)] public float bright1;

    // For calibration result
    public CalResult(byte[] src)
    {
      Stx = BitConverter.ToUInt16(src, 0);
      iter = src[2];
      flags = src[3];
      current0 = BitConverter.ToSingle(src, 4);
      offset0 = BitConverter.ToSingle(src, 8);
      current1 = BitConverter.ToSingle(src, 12);
      offset1 = BitConverter.ToSingle(src, 16);
      dark0 = BitConverter.ToSingle(src, 20);
      bright0 = BitConverter.ToSingle(src, 24);
      dark1 = BitConverter.ToSingle(src, 28);
      bright1 = BitConverter.ToSingle(src, 32);
    }
    public bool isCh0Done() { return (0 != (flags & 1)); }
    public bool isCh1Done() { return (0 != (flags & 2)); }
    public bool isFinal() { return (0 != (flags & 0x80)); }
    public bool isSuccessful() { return (0x3 != (flags & 0x3)); }

  }
  #endregion
  public class TypeUtil<T> where T : struct
  {
    public static byte[] StructureToByteArray(T structure) 
    {
      int size = Marshal.SizeOf(structure);
      byte[] byteArray = new byte[size];
      IntPtr ptr = Marshal.AllocHGlobal(size);
      Marshal.StructureToPtr(structure, ptr, true); // Marshal data from managed struct to unmanaged memory
      Marshal.Copy(ptr, byteArray, 0, size); // Copy data from unmanaged memory to byte array
      Marshal.FreeHGlobal(ptr); // Free the unmanaged memory
      return byteArray;
    }
    public static T ByteArrayToStructure(byte[] arr) 
    {
      T obj = new T();
      int size = Marshal.SizeOf(obj);
      IntPtr ptr = Marshal.AllocHGlobal(size);
      Marshal.Copy(arr, 0, ptr, size);
      obj = (T)Marshal.PtrToStructure(ptr, typeof(T));
      Marshal.FreeHGlobal(ptr);
      return obj;
    }
  }
}

