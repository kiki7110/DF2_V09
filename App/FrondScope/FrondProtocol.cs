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
  public delegate void PacketDelegate(FrondPacket packet);
  public delegate void Connected(bool state);
  public delegate void AcquisitionState(bool active);
  public delegate void CalibrationDone(CalResult result);
  //public static class PacketCount
  //{
  //  public static UInt32 Count = 0;
  //}
  public partial class FrondProtocol : IDisposable
  {
    private const byte SYNC_PATTERN = 0xa5;
    private const int NUM_BUFS = 16;
    private SerialPort? _port;
    private CancellationTokenSource? _cts;
    private bool _bActive;
    private UInt16 _sampleRateKHz;
    private int _packet_size;
    private List<byte[]> _buffer;
    private int _buf_index, _data_index;
    private uint _packets_to_receive;
    private uint _packet_cnt;

    private FileStream? _fs;
    private string _folder;

    public event PacketDelegate? PacketReceived;
    public event Connected? Connected;
    public event AcquisitionState? StateChange;
    public CalibrationDone? calibrationDone;

    private BlockingCollection<byte[]> _packetQ;
    private Thread? _thread;
    private Thread? _thPortMonitor;

    public string BaseFolder
    {
      private get { return _folder; }
      set { _folder = value; }
    }
    public void OpenArchiver(string file_name, DataHeader hdr)
    {
      if (null == _fs)
      {
        string name = _folder + @"\Data\" + file_name;
        CloseArchiver();

        _fs = File.Create(name, Settings.Default.DiskBuffer, FileOptions.SequentialScan);
        byte[] header = hdr.GetBytes();
        _fs?.Write(header, 0, header.Length);
        _fs.Flush();
      }
    }

    public void OpenArchiver(string file_name, TestParam param)
    {
      if (null == _fs)
      {
        string name = _folder + @"\Data\" + file_name;
        CloseArchiver();

        //uint packet_time = (uint)Math.Ceiling(512.0 / Settings.Default.adcKHz);   //  in ms

        //param.time = (param.time + packet_time - 1) / packet_time;
        TestHeader hdr = new TestHeader(param, _sampleRateKHz);
        _fs = File.Create(name, Settings.Default.DiskBuffer, FileOptions.SequentialScan);
        byte[] ba = TestHeader.ToByteArray(hdr);
        _fs?.Write(ba, 0, ba.Length);

        _fs?.Flush();
      }
    }

    public void CloseArchiver(long length = long.MaxValue)
    {
      if (null != _fs)
      {
        do { Thread.Sleep(10); }
        while (_packetQ.Count > 0);


        _fs.Flush();
        if (length < _fs.Length)
          _fs.SetLength(length);

        _fs.Close();
      }
      _fs = null;
    }
    public static bool IsConnected { get; private set; }

    public uint PacketsToAcquire
    {
      get { return _packets_to_receive; }
      set { _packets_to_receive = value; }
    }

    /// <summary>
    /// If raw data is saved to disk
    /// </summary>
    public FrondProtocol()
    {
      _folder = string.Empty;
      _fs = null;
      _packet_size = FrondPacket.PacketBytes;
      _packets_to_receive = 0xffffffff;
      _packet_cnt = 0;
      _sampleRateKHz = 10;
      IsConnected = false;
      _buffer = new List<byte[]>();
      for (int i = 0; i < NUM_BUFS; i++)
        _buffer.Add(new byte[_packet_size]);

      //Array.Clear(_cmdBuffer, 0, 64);
      //_cmdBuffer[0] = SYNC_PATTERN;

      _buf_index = _data_index = 0;
      _cts = new CancellationTokenSource();

      _packetQ = new BlockingCollection<byte[]>();
      _thread = new Thread(FrondProtocol.ArchiveThread);
      _thread?.Start(this);


      _thPortMonitor = (Settings.Default.UsbPolling)? new Thread(FrondProtocol.Monitor): null;
    }

    public void ResetPacketEvent()
    {
      if (null != PacketReceived)
      {
        foreach (Delegate d in PacketReceived.GetInvocationList())
        {
          PacketReceived -= (PacketDelegate)d;
        }
      }
    }

    // Making USB connection
    public void TryConnect()
    {
      System.Threading.ThreadPool.QueueUserWorkItem(o =>
      {
        CancellationToken token = (CancellationToken)o;
        if (!token.IsCancellationRequested)
        {
          taskConnection();
        }
      }, _cts.Token);
    }
    private void taskConnection()
    {
      bool bContinue = true;
      while (bContinue)
      {
        string name = findPort();

        if (name != String.Empty)
        {
          _thPortMonitor?.Start(this);
          _port = new SerialPort(name);
          _port.BaudRate = 921600;
          _port.DataBits = 8;
          _port.Handshake = Handshake.None;
          _port.StopBits = StopBits.One;
          _port.ReceivedBytesThreshold = FrondPacket.PacketBytes; // 2048;
          _port.ReadBufferSize = 4 * 2048;
          _port.ReadTimeout = SerialPort.InfiniteTimeout;

          try
          {
            _port.Open();

            Active = false;  // stop streaming in case
            Thread.Sleep(100);

            _port.DiscardOutBuffer();
            _port.DiscardInBuffer();

            bContinue = false;
            IsConnected = true;
            Connected?.Invoke(IsConnected);
            _port.DataReceived += OnAcquisitionData;
            _port.ErrorReceived += OnSerialError;
          }
          catch (Exception)
          {
            _port.Dispose();
            Thread.Sleep(500);
            continue;
          }
        }
        Thread.Sleep(10);
      } // while

    }
    private void OnSerialError(object sender, SerialErrorReceivedEventArgs e)
    {
      System.Diagnostics.Debug.WriteLine("Port error");
      lock (_port)
      {
        _port.DiscardOutBuffer();
        _port.DiscardInBuffer();

      }
    }
    public void Dispose()
    {
      _cts?.Cancel();
      if (null == _port)
        return;

      _cts?.Dispose();

      lock (_port)
      {
        //_port.DataReceived -= OnAcquisitionData;
        //_port.DataReceived -= OnCalibrationData;
        Thread.Sleep(1000);
        _port.Dispose();


        if (null != _thread)
        {
          _thread.Interrupt();
          _thread.Join();
        }
        if (null != _thPortMonitor)
        {
          _thPortMonitor.Interrupt();
          _thPortMonitor.Join();
        }

        CloseArchiver();
        _packetQ.Dispose();  // an exception causes thread to exit

        _port = null;
        _thread = _thPortMonitor = null;
      }
      //catch (Exception) { }
      _buffer.Clear();
    }
    public void ResetBuffer()
    {
      _data_index = _buf_index = 0;
      for (int i = 0; i < NUM_BUFS; i++)
      {
        Array.Clear(_buffer[i]);
      }
      if ((null != _port) && (_port.IsOpen))
      {
        _port.DiscardInBuffer();
        _port.DiscardOutBuffer();
      }
    }
    public void Send(CmdBase cmd)
    {
      if (null != _port)
      {
        try
        {
          lock (_port)
          {
            byte[] msg = cmd.GetBytes();
            _port?.Write(msg, 0, msg.Length); //, 0, msg[3] + 4); 
          }
          Thread.Sleep(10);
        }
        catch (Exception ex) 
        { 
        }
      }
    }

    
    private void OnCalibrationData(object sender, SerialDataReceivedEventArgs e)
    {
      try
      {
        try
        {
          lock (_port)
          {
            int n = 0;

            while (n < 64)
            {
              n += _port.Read(_buffer[0], 0, 64 - n);
            }
            if (n >= 64)
            {
              CalResult result = new CalResult(_buffer[0].ToArray());

              calibrationDone?.Invoke(result);

              if (0 != (result.flags & 0x80))
              {
                _port.DataReceived -= OnCalibrationData; // new RxHandler(this.acqRxHandler);
                _port.DataReceived += OnAcquisitionData; // new RxHandler(this.acqRxHandler);
                _port.DiscardInBuffer();
                _port.DiscardOutBuffer();
                _buf_index = _data_index = 0;
                _packet_cnt = 0;
                _packets_to_receive = 0xffffffff;

                //_calSem.Release();
              }
            }
          }
        }
        catch (Exception ex)
        {
          Debug.WriteLine(ex.Message);
          return;
        }
      }
      catch (Exception ex) { }

    }

    private void OnAcquisitionData(object sender, SerialDataReceivedEventArgs e)
    {
      int n = 0;

      try
      {
        try
        {
          lock (_port)
          { n = _port.Read(_buffer[_buf_index], _data_index, _packet_size - _data_index); }
        }
        catch (Exception ex)
        {
          Debug.WriteLine(ex.Message);
          return;

        }
        if (n > 0)
        {
          _data_index += n;
          if (_data_index == _packet_size)
          {
            _packet_cnt++;
            int bufIdx = _buf_index++;
            _data_index = 0;
            _buf_index %= NUM_BUFS;

            //WaveBuffer wa = new WaveBuffer(_buffer[bufIdx]);
            //short[] sa = wa.ShortBuffer;
            _packetQ.Add(_buffer[bufIdx]);
            //FrondPacket packet = new FrondPacket(_buffer[bufIdx]);
            //PacketReceived?.Invoke(packet);

            if (_packet_cnt >= _packets_to_receive)  // stop here
            {
              _packet_cnt = 0;
              System.Threading.ThreadPool.QueueUserWorkItem(O =>
              {
                SetAcquisitionState(false);
                StateChange?.Invoke(false);
              });
            }
            //FrondPacket packet = new FrondPacket(_buffer[bufIdx]);
            // make a copy and queue it to thread
          }
        }
      }
      catch (Exception ex) { }
    }


    private String findPort()
    {
      String sz;
      bool found = false;

      /* MS driver
      List<String> szPorts = ComPortNames();
      if (szPorts.Count > 0)
      {
        return szPorts[0];
      }
      */

      // ST VCP driver
      try
      {
        ManagementObjectSearcher searcher =
            new ManagementObjectSearcher("root\\CIMV2",
            "SELECT * FROM Win32_SerialPort");

        foreach (ManagementObject queryObj in searcher.Get())
        {

          sz = queryObj["Name"].ToString();
          if (/*sz.Contains("USB Serial Device") ||*/
              sz.Contains("STMicroelectronics Virtual COM Port")
              )
            return queryObj["DeviceID"].ToString();
        }
      }
      catch (ManagementException e)
      {
        MessageBox.Show("An error occurred while querying for WMI data: " + e.Message);
      }

      return String.Empty;
    }

    /*
    List<string> ComPortNames()
    {
      String pattern = "^VID_0483.PID_5740";
      Regex _rx = new Regex(pattern, RegexOptions.IgnoreCase);
      List<string> comports = new List<string>();
      RegistryKey rk1 = Registry.LocalMachine;
      RegistryKey rk2 = rk1.OpenSubKey("SYSTEM\\CurrentControlSet\\Enum");
      foreach (String s3 in rk2.GetSubKeyNames())
      {
        RegistryKey rk3 = rk2.OpenSubKey(s3);
        foreach (String s in rk3.GetSubKeyNames())
        {
          if (_rx.Match(s).Success)
          {
            RegistryKey rk4 = rk3.OpenSubKey(s);
            foreach (String s2 in rk4.GetSubKeyNames())
            {
              RegistryKey rk5 = rk4.OpenSubKey(s2);
              RegistryKey rk6 = rk5.OpenSubKey("Device Parameters");
              comports.Add((string)rk6.GetValue("PortName"));
            }
          }
        }
      }
      return comports;
    }
    */
    private void WriteLoop()
    {
      //FrondPacket packet;
      byte[] ba;
      while (true)
      {
        try
        {
          if (_packetQ.TryTake(out ba, 100))
          {
            FrondPacket packet = new FrondPacket(ba);
            PacketReceived?.Invoke(packet);
            if (null != _fs)
            {
              _fs.Write(ba, 0, ba.Length);
              //Span<byte> bytes = MemoryMarshal.Cast<Sample_t, byte>(packet._buf);
              //_fs?.Write(bytes.ToArray(), 0, 2048); // 8, 2040);
            }
          }
        }
        catch (Exception ex) // ThreadInterrupt, Q disposed
        {
          return;
        }
      }
    }
    public static void ArchiveThread(Object arg)
    {
      FrondProtocol proto = (FrondProtocol)arg;

      proto.WriteLoop();

    }


    public static void Monitor(Object arg)
    {
      FrondProtocol proto = (FrondProtocol)arg;

      while (true)
      {
        try
        {
          if (String.Empty == proto.findPort())
          {
            FrondProtocol.IsConnected = false;
            proto.Connected?.Invoke(false);
          }
          Thread.Sleep(500);
        }
        catch (Exception ex)
        {
          return;
        }
      } // while
    } // Monitor
  }
}
