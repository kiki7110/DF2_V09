using DocumentFormat.OpenXml.Spreadsheet;
using DocumentFormat.OpenXml.Wordprocessing;
using Microsoft.Win32;
using System;
using System.Collections.Concurrent;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.IO.Ports;
using System.Linq;
using System.Management;
using System.Net.Sockets;
using System.Runtime.ConstrainedExecution;
using System.Runtime.InteropServices;
using System.Runtime.Serialization.Formatters.Binary;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;
using System.Threading.Tasks;
using System.Web.Services.Description;
using System.Windows;
using Windows.System.Threading;
using static FrondScope.short2_t;

namespace FrondScope
{
  public partial class FrondProtocol
  {

    public bool Active
    {
      get { return _bActive; }
      set
      {
        if (value)
        {
          _packet_cnt = 0;
          SetAcquisitionState(true);
        }
        else
        {
          //_cts?.Cancel();
          SetAcquisitionState(false);
          do { Thread.Sleep(100); } while (_packetQ.Count > 0);
        }
      }
    }

    public bool SwapChannels
    {
      set
      {
        SwapCmd cmd = new SwapCmd(value);
        Send(cmd);
      }
    }
    public void startAutoCal(CalParam? param)
    {
      CmdBase cmd;
      byte[] ba;
      if (param.HasValue)
      {
        lock (_port)
        {
          _port.DataReceived -= OnAcquisitionData;
          _port.DataReceived += OnCalibrationData;
          _port.DiscardInBuffer();
          _port.DiscardOutBuffer();
          //_port.ReceivedBytesThreshold = 64;
        }
        cmd = new AutoCalCmd(param.Value);
      }
      else
      {
        cmd = new CancelCalCmd();
        //_calSem.WaitOne(3000);
        lock (_port)
        {
          _port.DataReceived -= OnCalibrationData;
          _port.DataReceived += OnAcquisitionData;
          _port.DiscardInBuffer();
          _port.DiscardOutBuffer();
          //_port.ReceivedBytesThreshold = 2048;
        }
      }
      Send(cmd);
    }
    public bool CalMode
    {
      set
      {
        CalModeCmd cmd = new CalModeCmd(value);
        Send(cmd);
      }
    }

    public void SetSamplingRate(UInt32 freq)
    {
      RateCmd cmd = new RateCmd(freq);

      Send(cmd);

      _sampleRateKHz = (UInt16)freq;

    }
    public void SetLaser1Current(uint cur)
    {
      CurrentCmd cmd = new CurrentCmd((UInt16)cur, channel_e.CHANNEL_0);
      Send(cmd);
    }
    public void SetChannel1Offset(uint offset)
    {
      OffsetCmd cmd = new OffsetCmd((byte)offset, channel_e.CHANNEL_0);
      Send(cmd);
    }
    public void SetChannel1Gain(uint gain)
    {
      GainCmd cmd = new GainCmd((UInt16)gain, channel_e.CHANNEL_0);
      Send(cmd);
    }
    public void SetLaser2Current(uint cur)
    {
      CurrentCmd cmd = new CurrentCmd((UInt16)cur, channel_e.CHANNEL_1);
      Send(cmd);
    }
    public void SetChannel2Offset(uint offset)
    {
      OffsetCmd cmd = new OffsetCmd((byte)offset, channel_e.CHANNEL_1);
      Send(cmd);
    }
    public void SetChannel2Gain(uint gain)
    {
      GainCmd cmd = new GainCmd((UInt16)gain, channel_e.CHANNEL_1);
      Send(cmd);
    }

    public void loadTestParam(TestParam param)
    {
      ScriptCmd cmd = new ScriptCmd(param);
      Send(cmd);

      uint samples = (uint)(_sampleRateKHz * param.time);   // TestParam.Time is in ms

      PacketsToAcquire = 1 +  (samples + 511) / 512;  // round up, and add 1 more packers

    }
    public void setPga(byte index, byte pga)
    {
      PgaCmd cmd = new PgaCmd(pga, (channel_e)index);
      Send(cmd);
    }

    public void selectDataSource(byte src)
    {
      SwitchCmd cmd = new SwitchCmd(src);
      Send(cmd);
    }

    public void sendCleanParam(cleanParam_t param)
    {
      CleanParamCmd cmd = new CleanParamCmd(param);
      Send(cmd);
    }

    private bool SetAcquisitionState(bool state)
    {
      bool bPrev = _bActive;
      if (IsConnected)
      {
        if (state != _bActive)
        {
          StateCmd cmd = new StateCmd(state);
          Send(cmd);
          _bActive = state;
          if (!state)
          {
            lock (_port)
            {
              _buf_index = _data_index = 0;
              _port.DiscardInBuffer();
            }
          }
        }
      }
      return bPrev;
    }
  }
}
