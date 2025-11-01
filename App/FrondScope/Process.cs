using System;
using System.Collections.Generic;
using System.Linq;
using System.Text;
using System.Threading;
using System.Collections.Concurrent;
using System.Windows;
using FrondScope;
using static System.Windows.Forms.AxHost;
using System.IO;
using System.Data;
using System.Runtime.InteropServices;
using System.Diagnostics;
using static FrondScope.short2_t;

namespace FrondScope
{
  public delegate void NewLocation(float x);  // relative
  public delegate void NewAbsLocation(float x, UInt32 locked);
  public delegate void SimulationDone(double ms);

  public enum CleanThreshold_e
  {
    CH0_T_L, CH0_T_H, CH1_T_L, CH1_T_H
  }

  // Callback for C++ 
  // location.x = relative, y = absolute
  [UnmanagedFunctionPointer(CallingConvention.StdCall)]
  public delegate void RelativeCallback(float x);

  [UnmanagedFunctionPointer(CallingConvention.StdCall)]
  public delegate void AbsoluteCallback(float x, UInt32 locked);

  public partial class Process
  {
    [DllImport(@"FrondAlg.dll", EntryPoint = "InitAlgorithm", CallingConvention = CallingConvention.Cdecl)]
    public static extern void InitAlgorithm(string folder, RelativeCallback pfnRel, AbsoluteCallback pfnAbs, Parameters param);

    [DllImport(@"FrondAlg.dll", EntryPoint = "ReloadParameters", CallingConvention = CallingConvention.Cdecl)]
    public static extern void ReloadParameters(string folder);

    // process raw ADC data
    [DllImport(@"FrondAlg.dll", EntryPoint = "OnPacket", CallingConvention = CallingConvention.Cdecl)]
    public static extern void OnPacket(UInt16[] buf, int nPairs);

    // process pre-cleaned data
    [DllImport(@"FrondAlg.dll", EntryPoint = "OnCleanData", CallingConvention = CallingConvention.Cdecl)]
    public static extern void OnCleanData(UInt16[] buf, int nPairs);

    [DllImport(@"FrondAlg.dll", EntryPoint = "ResetState", CallingConvention = CallingConvention.Cdecl)]
    public static extern void ResetState();

    [DllImport(@"FrondAlg.dll", EntryPoint = "EnableArchiving", CallingConvention = CallingConvention.Cdecl)]
    public static extern void EnableArchiving(string name_no_ext);

    [DllImport(@"FrondAlg.dll", EntryPoint = "CloseArchive", CallingConvention = CallingConvention.Cdecl)]
    public static extern void CloseArchive();

    [DllImport(@"FrondAlg.dll", EntryPoint = "SetCleanThreshold", CallingConvention = CallingConvention.Cdecl)]
    public static extern void SetCleanThreshold(int sel, UInt16 T);

    // Bar code spacing ratio
    [DllImport(@"FrondAlg.dll", EntryPoint = "SetSpaceParam", CallingConvention = CallingConvention.Cdecl)]
    public static extern void SetSpaceParam(float space);

    [DllImport(@"FrondAlg.dll", EntryPoint = "GetThreshold", CallingConvention = CallingConvention.Cdecl)]
    public static extern void GetThreshold(ref float2_t T);

    // callbacks
    public event NewLocation? relLocationChanged;
    public event NewAbsLocation? absLocationChanged;

    public event SimulationDone? SimulationCompleted;

    private RelativeCallback? _relCallback = null;
    private AbsoluteCallback? _absCallback = null;
    private float _minMove;
    private string _folder;
    //private BinaryWriter? _br;

    public Process(string basefolder)
    {
      Parameters param = new Parameters();
      _minMove = param.minMove_mm;
      _folder = basefolder;
      _relCallback = new RelativeCallback(relLocationDelegate);
      _absCallback = new AbsoluteCallback(absLocationDelegate);
      InitAlgorithm(_folder, _relCallback, _absCallback, param);
    }
    public void Reset()
    {
      ResetState();
    }

    public void SetLocationHandler(NewLocation rel, NewAbsLocation abs)
    {
      if (null != relLocationChanged)
      {
        foreach (Delegate d in relLocationChanged.GetInvocationList())
        {
          relLocationChanged -= (NewLocation)d;
        }
      }
      if (null != absLocationChanged)
      {
        foreach (Delegate d in absLocationChanged.GetInvocationList())
        {
          absLocationChanged -= (NewAbsLocation)d;
        }
      }
      relLocationChanged += rel;
      absLocationChanged += abs;

    }

    public void SetThreshold( CleanThreshold_e e, UInt16 val)
    {
      int n = (int)e;

      SetCleanThreshold(n, val);
    }

    public void SetSensorSpacing(float val)
    {
      SetSpaceParam(val);
    }
    /// <summary>
    /// Set path for archiving result data, only used for injection
    /// </summary>
    public String ArchiveData
    {
      get { return string.Empty; }
      set { EnableArchiving(value); }
    }
    public void OnPacket(FrondPacket pa)
    {
      int n = FrondPacket.DefaultSamples; // 2 channels
      Sample_t[] sampleArray = pa.Samples;

      OnPacket(sampleArray, n);
      //OnShortPacket(sampleArray, n);

    }

    public void LoadParam(string folder)
    {
      ReloadParameters(folder);
    }

    public void OnSample(UInt16[] pair, int nPairs)  // a pair of sample
    {
      int start = 0;
      while (nPairs > FrondPacket.DefaultSamples)
      {
        OnPacket(pair.Skip(start).ToArray(), FrondPacket.DefaultSamples); // nPairs);
        start += 2 * FrondPacket.DefaultSamples;
        nPairs -= FrondPacket.DefaultSamples;
        Thread.Sleep(10);
      }
      if (nPairs>0)
        OnPacket(pair.Skip(start).ToArray(), nPairs);
    }

    public void OnCleanSample(UInt16[] pair, int nPairs)  // a pair of sample
    {
      int start = 0;
      while (nPairs > FrondPacket.DefaultSamples)
      {
        OnCleanData(pair.Skip(start).ToArray(), FrondPacket.DefaultSamples); // nPairs);
        start += 2 * FrondPacket.DefaultSamples;
        nPairs -= FrondPacket.DefaultSamples;
        Thread.Sleep(10);
      }
      if (nPairs > 0)
      {
        OnCleanData(pair.Skip(start).ToArray(), nPairs); // nPairs);
        Thread.Sleep(10);
      }
    }

    public void End()
    {
      Reset();
      CloseArchive();
    }

    // 'Location: {rel, abs}
    private void relLocationDelegate(float relx)
    {
      relLocationChanged?.Invoke(relx);
    }
    private void absLocationDelegate(float absx, UInt32 locked)
    {
      absLocationChanged?.Invoke(absx, locked);
    }
  }
}
