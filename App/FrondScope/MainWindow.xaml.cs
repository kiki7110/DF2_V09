// Copyright (c) Microsoft Corporation. All Rights Reserved.
// Licensed under the MIT License.

using System;
using System.IO;
using System.Linq;
using System.Threading;
using System.Collections.Generic;
using System.Windows;
using System.Windows.Data;
using System.Windows.Media;
using InteractiveDataDisplay.WPF;
//using ICG.NetCore.Utilities.Spreadsheet;
//using Microsoft.Extensions.DependencyInjection;
//using FrondScope.Models;
using System.Windows.Forms;
using System.Windows.Input;
using System.Windows.Media.Imaging;
using System.ComponentModel;
using static System.Windows.Forms.VisualStyles.VisualStyleElement.TaskbarClock;
using System.DirectoryServices.ActiveDirectory;
using System.Runtime.CompilerServices;
//using DocumentFormat.OpenXml.Wordprocessing;
using System.Windows.Controls;
using System.Xml;
using Microsoft.Win32;
using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Windows.Threading;
using System.Windows.Media.Animation;
using DocumentFormat.OpenXml.Wordprocessing;
using System.Drawing;
using DocumentFormat.OpenXml.Spreadsheet;
using DocumentFormat.OpenXml.Drawing;
using DocumentFormat.OpenXml.Vml;
using System.Globalization;
using System.Windows.Markup;
using System.Text;
using System.IO.Compression;
using DocumentFormat.OpenXml.Vml.Office;
using DocumentFormat.OpenXml.Office.CustomXsn;

//using DocumentFormat.OpenXml.Office2013.Drawing.ChartStyle;

namespace FrondScope
{

  public enum acq_state_e { STOP, PAUSE, START };

  /// <summary>
  /// Interaction logic for MainWindow.xaml
  /// </summary>
  public partial class MainWindow : Window, INotifyPropertyChanged
  {
    private static FrondProtocol _protocol = new FrondProtocol();
    private static CalParam _calParam = new CalParam();
    private static bool _autoCal = false;

    public ScopeView ScopeView { get; private set; }
    public DetectView DetectView { get; private set; }
    private string _archiveName;
    private acq_state_e _state;
    private Process _process;
    private int _lockCnt;
    private DataHeader _dataHeader;
    private AutoResetEvent _evScriptLine;

    [FlagsAttribute]
    public enum EXECUTION_STATE : uint
    {
      ES_AWAYMODE_REQUIRED = 0x00000040,
      ES_CONTINUOUS = 0x80000000,
      ES_DISPLAY_REQUIRED = 0x00000002,
      ES_SYSTEM_REQUIRED = 0x00000001
      // Legacy flag, should not be used.
      // ES_USER_PRESENT = 0x00000004
    }

    public bool ScopeActive { get; set; }

    public event PropertyChangedEventHandler? PropertyChanged;
    private void NotifyPropertyChanged(string propertyName)
    {
      if (PropertyChanged != null)
      {
        PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(propertyName));
      }
    }

    public Process Processor // data processing class, wrapper for Algorithm
    {
      get { return _process; }
      private set { }
    }

    public string BaseFolder  // where param files are
    {
      get { return System.AppDomain.CurrentDomain.BaseDirectory; }
      private set { }
    }
    // This is folder + file_name, without extension
    [DllImport("kernel32.dll", CharSet = CharSet.Auto, SetLastError = true)]
    static extern EXECUTION_STATE SetThreadExecutionState(EXECUTION_STATE esFlags);

    public MainWindow()
    {
      //InActive = true;
      InitializeComponent();
      DataContext = this;

      SystemEvents.PowerModeChanged += new PowerModeChangedEventHandler(powerModeHandler);

      _evScriptLine = new AutoResetEvent(false);

      _process = new Process(BaseFolder);

      ScopeView = new ScopeView(this);
      DetectView = new DetectView(this);
      ScopeView.IsHitTestVisible = false;
      DetectView.IsHitTestVisible = true;  //12072022
      _protocol.BaseFolder = BaseFolder;
      _state = acq_state_e.STOP;

      ScopeActive = true;

      cbDataSrc.Items.Add("ADC");
      cbDataSrc.Items.Add("Clean");

      if (0 == Settings.Default.Developer)
      {
        btnSim.IsEnabled = false;
        tbT0_l.IsEnabled = tbT0_h.IsEnabled = tbT1_l.IsEnabled = tbT1_h.IsEnabled = false;
        btnSim.Visibility = Visibility.Hidden;
        tbT0_l.Visibility = tbT0_h.Visibility = tbT1_l.Visibility = tbT1_h.Visibility = Visibility.Hidden;
      }
      else
      {
        // these need to call board, they won't be enabled until connected
        tbT0_l.IsEnabled = tbT0_h.IsEnabled = tbT1_l.IsEnabled = tbT1_h.IsEnabled = false;
      }
      _protocol.Connected += connectedHandler;
      _protocol.StateChange += acqStateHandler;
      _protocol.PacketReceived += ScopeView.PacketHandler;
      _process.SetLocationHandler(ScopeView.ChangeRelativePosition, ScopeView.ChangeAbsolutePosition);

      led.ColorOn = System.Windows.Media.Colors.LawnGreen;
      led.ColorOff = System.Windows.Media.Colors.LightGray;
      led.ColorBusy = System.Windows.Media.Colors.Red;

      // load parameter files
      _dataHeader = new DataHeader();
      lblPath.Content = BaseFolder + "Param\\Default";
      tbSpacing.IsEnabled = true;
      _lockCnt = 1;
      loadDefaults(lblPath.Content as string);

      laserG1.Value = Settings.Default.LD1;
      laserG2.Value = Settings.Default.LD2;
      Offset1.Value = Settings.Default.Offset1;
      Offset2.Value = Settings.Default.Offset2;
      Gain1.Value = Settings.Default.Gain1;
      Gain2.Value = Settings.Default.Gain2;

      // Auto CAL parameters
      _calParam.nominalLaserScaleFactor = Settings.Default.nominalLaserScaleFactor;
      _calParam.nominalOutputOffset = Settings.Default.nominalOutputOffset;
      _calParam.nominalOffsetScaleFactor = Settings.Default.nominalOffsetScaleFactor;
      _calParam.initLaserProg = Settings.Default.initLaserProg;
      _calParam.initOffsetProg = Settings.Default.initOffsetProg;
      _calParam.initTargetBright = Settings.Default.initTargetBright;
      _calParam.initTargetDark = Settings.Default.initTargetDark;
      _calParam.finalTargetDark = Settings.Default.finalTargetDark;
      _calParam.finalTargetBright = Settings.Default.finalTargetBright;
      _calParam.minLaserProg = Settings.Default.minLaserProg;
      _calParam.maxLaserProg = Settings.Default.maxLaserProg;
      _calParam.minOffsetProg = Settings.Default.minOffsetProg;
      _calParam.maxOffsetProg = Settings.Default.maxOffsetProg;

      //this.SizeChanged += MainWindow_SizeChanged;
      laserG1.OnValueChanged += changeLaser1Current;
      Offset1.OnValueChanged += changeChannel1Offset;
      Gain1.OnValueChanged += changeChannel1Gain;
      laserG2.OnValueChanged += changeLaser2Current;
      Offset2.OnValueChanged += changeChannel2Offset;
      Gain2.OnValueChanged += changeChannel2Gain;

      this.IsEnabled = false;

      //compressData(BaseFolder + @"Data\", "staticCalibrationFile0", 5);

    }

    // handle system power changes
    private void powerModeHandler(object sender, PowerModeChangedEventArgs e)
    {
      if (e.Mode == PowerModes.Suspend)
      {
        if (null != _protocol)
        {
          _protocol.Active = false;
          _protocol.Dispose();
          _protocol = null;
          Dispatcher.Invoke(() =>
          {
            tbT0_l.IsEnabled = tbT0_h.IsEnabled = tbT1_l.IsEnabled = tbT1_h.IsEnabled = false;
            ScopeView.IsHitTestVisible = false;
            DetectView.IsHitTestVisible = false;
            led.ColorOff = System.Windows.Media.Colors.Gray;
            led.IsActive = false;
            btnStart.Content = "START";
          });  // Dispatcher

        }
      }
      else if (e.Mode == PowerModes.Resume)
      {
        if (null == _protocol)
        {
          _protocol = new FrondProtocol();
          _protocol.BaseFolder = BaseFolder;
          _protocol.Connected += connectedHandler;
          _protocol.StateChange += acqStateHandler;
          _protocol.PacketReceived += ScopeView.PacketHandler;
          _protocol.TryConnect();
        }
      }
    }
    public int LockCnt
    {
      get { return _lockCnt; }
    }
    //private void MainWindow_SizeChanged(object sender, SizeChangedEventArgs e)
    //{
    //  if (WindowState == System.Windows.WindowState.Normal)
    //  {
    //    WindowState = System.Windows.WindowState.Maximized;
    //  }
    //}
    private void WindowLoaded(object sender, RoutedEventArgs e)
    {
      btnScope.IsChecked = true;
      btnDetect.IsChecked = false;
      DisplayedUserControl.Content = ScopeView;
      DataContext = ScopeView;
      _protocol.TryConnect();
      //_protocol.PacketReceived += DetectView.PacketHandler;

      this.IsEnabled = true;
      //Prompt prompt = new Prompt(this);
      //prompt.Show();
      //prompt.Activate();
      if (Settings.Default.PmDisable)
      {
        SetThreadExecutionState(EXECUTION_STATE.ES_CONTINUOUS | EXECUTION_STATE.ES_AWAYMODE_REQUIRED | EXECUTION_STATE.ES_DISPLAY_REQUIRED | EXECUTION_STATE.ES_SYSTEM_REQUIRED);
      }


    }

    private void acqStateHandler(bool state)
    {
      if (false == state)
      {
        Dispatcher.Invoke(new Action(() =>
        {
          //_protocol.CloseArchiver();
          btnScope.IsEnabled = btnDetect.IsEnabled = true;
          btnSim.IsEnabled = true;
          tbT0_l.IsEnabled = tbT0_h.IsEnabled = tbT1_l.IsEnabled = tbT1_h.IsEnabled = true;
          btnStart.Content = "START";
          _evScriptLine.Set();
          DetectView.HelpContent = "";
        }
        ));
      }
    }

    // handler for USB connection state
    private void connectedHandler(bool state)
    {
      _state = acq_state_e.STOP;

      if (state)  // connected
      {
        //DataContext = DetectView;
        _protocol.ResetPacketEvent();

        if (ScopeActive)
          _protocol.PacketReceived += ScopeView.PacketHandler;
        else
          _protocol.PacketReceived += DetectView.PacketHandler;

        _protocol.CalMode = false; ;
        _protocol.SetSamplingRate(10000);
        _protocol.SwapChannels = (Settings.Default.SwapChannel);
        _protocol.sendCleanParam(_cp);
        _protocol.SetLaser1Current(laserG1.Value);
        _protocol.SetLaser2Current(laserG2.Value);
        _protocol.SetChannel1Offset(Offset1.Value);
        _protocol.SetChannel2Offset(Offset2.Value);
        _protocol.SetChannel1Gain(Gain1.Value);
        _protocol.SetChannel2Gain(Gain2.Value);

        Dispatcher.Invoke(() =>
          {
            tbT0_l.IsEnabled = tbT0_h.IsEnabled = tbT1_l.IsEnabled = tbT1_h.IsEnabled = true;
            ScopeView.IsHitTestVisible = true;
            DetectView.IsHitTestVisible = true;
            led.ColorOff = System.Windows.Media.Colors.Red;
            btnStart.Content = "START";
            btnScope.IsEnabled = btnDetect.IsEnabled = true;
          });
      }
      else
      {
        Dispatcher.Invoke(() =>
        {
          _protocol.Connected -= connectedHandler;
          //DataContext = DetectView;
          _protocol.ResetPacketEvent();

          _protocol.Dispose();
          tbT0_l.IsEnabled = tbT0_h.IsEnabled = tbT1_l.IsEnabled = tbT1_h.IsEnabled = false;
          ScopeView.IsHitTestVisible = false;
          DetectView.IsHitTestVisible = false;
          led.ColorOff = System.Windows.Media.Colors.Gray;
          led.IsActive = false;
          btnStart.Content = "START";
          _protocol = new FrondProtocol();
          _protocol.BaseFolder = BaseFolder;
          _protocol.Connected += connectedHandler;
          _protocol.TryConnect();
          btnScope.IsEnabled = btnDetect.IsEnabled = false;
        });  // Dispatcher

      } // else
    }

    // disposal
    private void Window_Closing(object sender, System.ComponentModel.CancelEventArgs e)
    {
      Mouse.OverrideCursor = System.Windows.Input.Cursors.Wait;

      Settings.Default.LD1 = (ushort)laserG1.Value;
      Settings.Default.LD2 = (ushort)laserG2.Value;
      Settings.Default.Offset1 = (byte)Offset1.Value;
      Settings.Default.Offset2 = (byte)Offset2.Value;
      Settings.Default.Gain1 = (ushort)Gain1.Value;
      Settings.Default.Gain2 = (ushort)Gain2.Value;

      _protocol.Active = false;
      Thread.Sleep(500);
      Thread CloseDown = new Thread(new ThreadStart(CloseSerialOnExit)); //close port in new thread 
      CloseDown.Start();

      DetectView.EndProcessing();

      LayoutRoot.Children.Remove(ScopeView);
      LayoutRoot.Children.Remove(DetectView);

      Settings.Default.Save();

      if (Settings.Default.PmDisable)
      {
        SetThreadExecutionState(EXECUTION_STATE.ES_CONTINUOUS);
      }


      Environment.Exit(-1);
      //System.IO.File.Delete(_protocol.GetArchiveFolder());
    }

    private void CloseSerialOnExit()
    {
      try
      {
        _protocol.Dispose();
        Mouse.OverrideCursor = null;
      }
      catch (Exception ex)
      {
      }
    }

    /// <summary>
    /// Switch to ScopeView
    /// </summary>
    /// <param name="sender"></param>
    /// <param name="e"></param>
    private void btnScope_Click(object sender, RoutedEventArgs e)
    {
      btnScope.IsChecked = true;
      btnDetect.IsChecked = false;
      ScopeActive = true;

      DisplayedUserControl.Content = ScopeView;
      //DataContext = ScopeView;
      _protocol.ResetPacketEvent();
      _protocol.PacketReceived += ScopeView.PacketHandler;
      _process.SetLocationHandler(ScopeView.ChangeRelativePosition, ScopeView.ChangeAbsolutePosition);
    }

    /// <summary>
    /// Switch to detect view
    /// </summary>
    /// <param name="sender"></param>
    /// <param name="e"></param>
    private void btnLocation_Click(object sender, RoutedEventArgs e)
    {
      btnScope.IsChecked = false;
      btnDetect.IsChecked = true;
      ScopeActive = false;
      DisplayedUserControl.Content = DetectView;
      //DataContext = DetectView;
      _protocol.ResetPacketEvent();
      _protocol.PacketReceived += DetectView.PacketHandler;
      _process.SetLocationHandler(DetectView.ChangeRelativePosition, DetectView.ChangeAbsolutePosition);
    }

    /// <summary>
    /// Handles mouse single click, from views
    /// returns result state
    /// </summary>
    public acq_state_e OnClick(object sender)
    {
      if (_state == acq_state_e.START)
      {
        _protocol.Active = false;
        _state = acq_state_e.PAUSE;

        if (sender is DetectView)
          DetectView.HelpContent = "Single Click to RESUME";

      }
      else if (_state == acq_state_e.PAUSE)
      {
        _protocol.Active = true;
        _state = acq_state_e.START;
        if (sender is DetectView)
          DetectView.HelpContent = "Single Click on display to PAUSE; Double Click to SET ZERO";
      }
      // else ignor for 'STOP'
      return _state;
    }

    // Start/Stop BUTTON
    /// <summary>
    /// Reset processing
    /// </summary>
    /// <param name="sender"></param>
    /// <param name="e"></param>
    private void btnStart_Click(object sender, RoutedEventArgs e)
    {
      if ((_state == acq_state_e.START) || (_state == acq_state_e.PAUSE)) // it is acquiring&processing data, to stop
      {
        startAcquisition(false);
        _protocol.CloseArchiver();
        btnScope.IsEnabled = btnDetect.IsEnabled = true;
        btnSim.IsEnabled = true;
        tbT0_l.IsEnabled = tbT0_h.IsEnabled = tbT1_l.IsEnabled = tbT1_h.IsEnabled = true;
        btnStart.Content = "START";
        DetectView.HelpContent = "";
      }
      else if (_state == acq_state_e.STOP) // to start from inactive
      {
        btnSim.IsEnabled = false;
        if (DetectView == DisplayedUserControl.Content)
          tbT0_l.IsEnabled = tbT0_h.IsEnabled = tbT1_l.IsEnabled = tbT1_h.IsEnabled = false;

        if (Settings.Default.SaveData)
        {
          string filename = tbFile.Text + "-" + DateTime.Now.ToString("yyyy_M_dd-HH_mm_ss.ADC", System.Globalization.CultureInfo.GetCultureInfo("en-US"));
          _protocol.OpenArchiver(filename, _dataHeader);
        }
        if (ScopeView == DisplayedUserControl.Content)
        {
          ScopeView.Reset();
        }
        else
        {
          //  DetectView.IsHitTestVisible = true;
          DetectView.ResetProcessing();
          DetectView.InjectMode = false;
          DetectView.HelpContent = "Single Click on display to PAUSE; Double Click to SET ZERO";

        }
        btnScope.IsEnabled = btnDetect.IsEnabled = false;

        _protocol.PacketsToAcquire = 0xffffffff;

        startAcquisition(true);
        btnStart.Content = "STOP";

      }
      // else { ignor}
    } // AcquisitionState 


    private void startAcquisition(bool state)
    {
      bool target = (ScopeView == DisplayedUserControl.Content);

      ScopeView.SetMode(ScopeMode.LIFE_MODE);
      if (state)
      {
        //btnSave.IsEnabled = false;
        //btnStart.Content = "Stop";
        if (_state == acq_state_e.STOP)
        {
          _protocol.ResetBuffer();
          ScopeView.Reset();
          DetectView.ResetProcessing();
        }
        // don't reset when resuming from 'PAUSE'
        _protocol.Active = true;
        led.IsActive = true;
        _state = acq_state_e.START;
      }
      else
      {
        _protocol.Active = false;
        //btnSave.IsEnabled = true;
        //btnStart.Content = "Start";
        led.IsActive = false;
        _state = acq_state_e.STOP;
      }
    }

    private void UpdateParamFromAdcFile(DataHeader header)
    {
      //setSpacing(header.Spacing);
      setThreshold(CleanThreshold_e.CH0_T_L, header.Ch0ThreshL);
      setThreshold(CleanThreshold_e.CH0_T_H, header.Ch0ThreshH);
      setThreshold(CleanThreshold_e.CH1_T_L, header.Ch1ThreshL);
      setThreshold(CleanThreshold_e.CH1_T_L, header.Ch1ThreshH);

      _protocol.SetSamplingRate((UInt32)header.ADCFreqKHz);

      //Dispatcher.Invoke(() =>
      //{
      //tbFreq.Text = header.ADCFreqKHz.ToString();
      tbSpacing.Text = header.Spacing.ToString("F2");
      tbT0_l.Text = header.Ch0ThreshL.ToString();
      tbT0_h.Text = header.Ch0ThreshH.ToString();
      tbT1_l.Text = header.Ch1ThreshL.ToString();
      tbT1_h.Text = header.Ch1ThreshH.ToString();
      //});
      _dataHeader = header;
    }

    /// <summary>
    /// Local simulation, inject ADC data
    /// </summary>
    /// Local Sim always uses DetectView
    /// 
    private void btnSim_Click(object sender, RoutedEventArgs e)
    {
      Microsoft.Win32.OpenFileDialog dlg = new Microsoft.Win32.OpenFileDialog();
      dlg.DefaultExt = ".bin"; // Default file extension
      dlg.Filter = "Data Files(*.adc; *.bin) | *.adc; *.bin | All files(*.*) | *.*";

      btnScope.IsChecked = false;
      btnDetect.IsChecked = true;
      DisplayedUserControl.Content = DetectView;
      DetectView.IsHitTestVisible = true;
      InvalidateVisual();
      //DataContext = DetectView;
      _protocol.ResetPacketEvent();
      _protocol.PacketReceived += DetectView.PacketHandler;

      btnScope.IsChecked = false;
      btnDetect.IsChecked = true;

      _process.SetLocationHandler(DetectView.ChangeRelativePosition, DetectView.ChangeAbsolutePosition);

      DetectView.InjectMode = true;
      Nullable<bool> result = dlg.ShowDialog();

      if (result == true)
      {
        // Open document
        //Process detect = new Process();
        //detect.LocalSim = true;
        //Process detect = DetectView.Detector;
        btnParam.IsEnabled = btnStart.IsEnabled = btnSim.IsEnabled = false;
        _process.Reset();
        DetectView.ChangeRelativePosition(0.0f);
        DetectView.ChangeAbsolutePosition(0.0f, 0);
        // in Local mode, all immediate data are stored
        _process.ArchiveData = System.IO.Path.GetFileNameWithoutExtension(dlg.FileName);

        DataHeader header = DataReader.ReadStruct<DataHeader>(dlg.FileName);
        UpdateParamFromAdcFile(header);

        UInt16[]? samples = DataReader.ReadArray<UInt16>(dlg.FileName, System.Runtime.InteropServices.Marshal.SizeOf(typeof(DataHeader)));
        if (samples != null)
        {
          ThreadPool.QueueUserWorkItem(o =>
          {
            DetectView.ResetProcessing();
            DetectView.ChangeRelativePosition(0);
            DetectView.ChangeAbsolutePosition(0, 0);


            _process.OnSample(samples, samples.Length / 2);
            Thread.Sleep(100); // samples.Length / 100);
            DetectView.InjectMode = false;
            _process.End();

            Dispatcher.Invoke(new Action(() =>
              {
                btnParam.IsEnabled = btnStart.IsEnabled = btnSim.IsEnabled = true;
              }
            ));

          });
          //Thread.Sleep(samples.Length / 100);
          //btnStart.IsEnabled = true;

        }
      }
    }

    // CHange parameter file
    private void btnParam_Click(object sender, RoutedEventArgs e)
    {
      FolderBrowserDialog dlg = new FolderBrowserDialog();

      dlg.SelectedPath = BaseFolder + "Param";

      if (dlg.ShowDialog() == System.Windows.Forms.DialogResult.OK)
      {
        string folder = dlg.SelectedPath;
        _process.LoadParam(folder);

        lblPath.Content = folder;

        loadDefaults(dlg.SelectedPath + "\\cleanparam.bin");
      }
    }

    private cleanParam_t _cp;
    private void loadDefaults(string folder)
    {
      _cp = DataReader.ReadStruct<cleanParam_t>(folder + "\\cleanparam.bin");
      param_t param = DataReader.ReadStruct<param_t>(folder + "\\param.bin");

      _lockCnt = param.nLock;
      tbLock.Text = param.nLock.ToString();
      tbFreq.Text = _cp.adcFs_KHz.ToString();
      tbSpacing.Text = param.ratioThres.ToString("F2");
      tbT0_l.Text = _cp.initLevelCh0_L.ToString();
      tbT0_h.Text = _cp.initLevelCh0_H.ToString();
      tbT1_l.Text = _cp.initLevelCh1_L.ToString();
      tbT1_h.Text = _cp.initLevelCh1_H.ToString();

      _dataHeader.ADCFreqKHz = (ushort)_cp.adcFs_KHz;
      _dataHeader.Ch0ThreshL = _cp.initLevelCh0_L;
      _dataHeader.Ch0ThreshH = _cp.initLevelCh0_H;
      _dataHeader.Ch1ThreshL = _cp.initLevelCh1_L;
      _dataHeader.Ch1ThreshH = _cp.initLevelCh1_H;
      _dataHeader.Spacing = param.ratioThres;
    }

    #region THRESHOLDS
    public static bool IsValid(string str)
    {
      int i;
      return int.TryParse(str, out i) && i >= 0 && i <= 65535;
    }
    private void tb_PreviewTextInput(object sender, TextCompositionEventArgs e)
    {
      System.Windows.Controls.TextBox tb = (System.Windows.Controls.TextBox)sender;
      e.Handled = !IsValid(tb.Text + e.Text);
    }

    private void setThreshold(CleanThreshold_e e, UInt16 val)
    {
      _process.SetThreshold(e, val);
    }

    /// <summary>
    /// Channel0 threshold low
    /// </summary>
    /// <param name="sender"></param>
    /// <param name="e"></param>
    private void tbT0_l_LostFocus(object sender, RoutedEventArgs e)
    {
      UInt16 t = UInt16.Parse(tbT0_l.Text);
      //ScopeView.SetCh0_TL(t);
      setThreshold(CleanThreshold_e.CH0_T_L, t);
      _dataHeader.Ch0ThreshL = t;
    }

    private void tbT0_l_KeyUp(object sender, System.Windows.Input.KeyEventArgs e)
    {
      if (e.Key == Key.Enter)
      {
        UInt16 t = UInt16.Parse(tbT0_l.Text);
        setThreshold(CleanThreshold_e.CH0_T_L, t);
        //ScopeView.SetCh0_TL(t);
        _dataHeader.Ch0ThreshL = t;
      }
    }

    /// Channel0 threshold High
    /// </summary>
    /// <param name="sender"></param>
    /// <param name="e"></param>
    private void tbT0_h_LostFocus(object sender, RoutedEventArgs e)
    {
      UInt16 t = UInt16.Parse(tbT0_h.Text);
      //ScopeView.SetCh0_TH(t);
      setThreshold(CleanThreshold_e.CH0_T_H, t);
      _dataHeader.Ch0ThreshH = t;
    }

    private void tbT0_h_KeyUp(object sender, System.Windows.Input.KeyEventArgs e)
    {
      if (e.Key == Key.Enter)
      {
        UInt16 t = UInt16.Parse(tbT0_h.Text);
        //ScopeView.SetCh0_TH(t);
        setThreshold(CleanThreshold_e.CH0_T_H, t);
        _dataHeader.Ch0ThreshH = t;
      }
    }
    /// <summary>
    /// Channel0 threshold low
    /// </summary>
    /// <param name="sender"></param>
    /// <param name="e"></param>
    private void tbT1_l_LostFocus(object sender, RoutedEventArgs e)
    {
      UInt16 t = UInt16.Parse(tbT1_l.Text);
      //ScopeView.SetCh1_TL(t);
      setThreshold(CleanThreshold_e.CH1_T_L, t);
      _dataHeader.Ch1ThreshL = t;
    }

    private void tbT1_l_KeyUp(object sender, System.Windows.Input.KeyEventArgs e)
    {
      if (e.Key == Key.Enter)
      {
        UInt16 t = UInt16.Parse(tbT1_l.Text);
        //ScopeView.SetCh1_TL(t);
        setThreshold(CleanThreshold_e.CH1_T_L, t);
        _dataHeader.Ch1ThreshL = t;
      }
    }

    /// Channel0 threshold High
    /// </summary>
    /// <param name="sender"></param>
    /// <param name="e"></param>
    private void tbT1_h_LostFocus(object sender, RoutedEventArgs e)
    {
      UInt16 t = UInt16.Parse(tbT1_h.Text);
      //ScopeView.SetCh1_TH(t);
      setThreshold(CleanThreshold_e.CH1_T_H, t);
      _dataHeader.Ch1ThreshH = t;
    }

    private void tbT1_h_KeyUp(object sender, System.Windows.Input.KeyEventArgs e)
    {
      if (e.Key == Key.Enter)
      {
        UInt16 t = UInt16.Parse(tbT1_h.Text);
        //ScopeView.SetCh1_TH(t);
        setThreshold(CleanThreshold_e.CH1_T_H, t);
        _dataHeader.Ch1ThreshH = t;
      }
    }
    #endregion THRESHOLDS

    /// Sensor spacing in um
    /// </summary>
    private void tbSpacing_LostFocus(object sender, RoutedEventArgs e)
    {
      //UInt16 t = UInt16.Parse(tbSpacing.Text);
      //float space = (200 + 600) / (2.0f * t);
      float space = float.Parse(tbSpacing.Text);
      setSpacing(space);
    }
    private void setSpacing(float space)
    {
      _process.SetSensorSpacing(space);
      _dataHeader.Spacing = space;
    }

    private void tbSpacing_KeyUp(object sender, System.Windows.Input.KeyEventArgs e)
    {
      if (e.Key == Key.Enter)
      {
        //UInt16 t = UInt16.Parse(tbSpacing.Text);
        //float space = (200 + 600) / (2.0f * t);
        float space = float.Parse(tbSpacing.Text);
        setSpacing(space);
        //setThreshold(CleanThreshold_e.CH1_T_H, t);
      }
    }

    private void tbFreq_LostFocus(object sender, RoutedEventArgs e)
    {
      UInt16 t = UInt16.Parse(tbFreq.Text);
      _dataHeader.ADCFreqKHz = t;
      _protocol.SetSamplingRate((UInt32)t);
    }

    // ADC sampling frequency
    private void tbFreq_KeyUp(object sender, System.Windows.Input.KeyEventArgs e)
    {
      if (e.Key == Key.Enter)
      {
        UInt16 t = UInt16.Parse(tbFreq.Text);
        _dataHeader.ADCFreqKHz = t;
        _protocol.SetSamplingRate((UInt32)t);
      }
    }

    // Laser current, gain and offset
    private void changeLaser1Current(uint cur)
    {
      _protocol.SetLaser1Current(cur);
    }
    private void changeChannel1Offset(uint offset)
    {
      _protocol.SetChannel1Offset(offset);
    }
    private void changeChannel1Gain(uint gain)
    {
      _protocol.SetChannel1Gain(gain);
    }
    private void changeLaser2Current(uint cur)
    {
      _protocol.SetLaser2Current(cur);
    }
    private void changeChannel2Offset(uint offset)
    {
      _protocol.SetChannel2Offset(offset);
    }
    private void changeChannel2Gain(uint gain)
    {
      _protocol.SetChannel2Gain(gain);
    }

    // Lock count
    private void tbLock_LostFocus(object sender, RoutedEventArgs e)
    {
      _lockCnt = Int32.Parse(tbLock.Text);
    }

    private void tbLock_KeyUp(object sender, System.Windows.Input.KeyEventArgs e)
    {
      if (e.Key == Key.Enter)
      {
        _lockCnt = Int32.Parse(tbLock.Text);
      }

    }

    // Expander state
    private void Expander_Expanded(object sender, RoutedEventArgs e)
    {
      exp.Background = new SolidColorBrush(System.Windows.Media.Color.FromArgb(0xff, 0xBB, 0xBD, 0xC3));
    }
    private void Expander_Collapsed(object sender, RoutedEventArgs e)
    {
      exp.Background = null;
    }

    /// <summary>
    ///  Handler for running data collection sciptt
    /// </summary>
    /// <param name="sender"></param>
    /// <param name="e"></param>
    private void btnScript_Click(object sender, RoutedEventArgs e)
    {
      startAcquisition(false);
      _protocol.CloseArchiver();

      //uint cur1 = laserG1.Value, cur2 = laserG2.Value;
      //uint offset1 = Offset1.Value, offset2 = Offset2.Value;
      //uint gain1 = Gain1.Value, gain2 = Gain2.Value;

      btnScript.IsChecked = true;
      btnScope.IsEnabled = btnDetect.IsEnabled =
      btnSim.IsEnabled = false;
      tbT0_l.IsEnabled = tbT0_h.IsEnabled = tbT1_l.IsEnabled = tbT1_h.IsEnabled = false;
      btnStart.IsEnabled = btnScript.IsEnabled = false;

      Microsoft.Win32.OpenFileDialog dlg = new Microsoft.Win32.OpenFileDialog();
      dlg.DefaultExt = ".txt";
      dlg.Filter = "Text Files (*.txt)|*.txt";
      dlg.InitialDirectory = Directory.GetCurrentDirectory() + @"\Param";

      if (true == dlg.ShowDialog())
      {
        string filename = dlg.FileName;

        List<TestParam> li = ScriptReader.readScript(dlg.FileName);
        int i = 0;
        filename = System.IO.Path.GetFileNameWithoutExtension(dlg.FileName);

        ScopeView.SetMode(ScopeMode.LIFE_MODE);
        _evScriptLine.Reset();
        ThreadPool.QueueUserWorkItem(o =>
        {
          executeScript(filename, li);
        });

        //foreach (TestParam param in li)
        //{
        //  _protocol.OpenArchiver(filename + "." + i.ToString(), param);
        //  uint samples = (uint)(Settings.Default.adcKHz * param.time);   // TestParam.Time is in ms

        //  _protocol.PacketsToAcquire = (samples + 511) / 512;  // round up


        //  _protocol.SetLaser1Current(param.current1);
        //  _protocol.SetLaser2Current(param.current2);

        //  _protocol.SetChannel1Offset(param.offset1);
        //  _protocol.SetChannel2Offset(param.offset2);

        //  _protocol.SetChannel1Gain(param.gain1);
        //  _protocol.SetChannel1Gain(param.gain2);
        //  i++;
        //  startAcquisition(true);
        //  _evScriptLine.WaitOne(2 * (int)param.time);
        //  startAcquisition(false);
        //  _protocol.CloseArchiver(16 + samples * 4);   // each sample is a pair of 2 U16

        //}
        //System.Windows.MessageBox.Show("Script finished", "");
      }
      //restore
      //_protocol.SetLaser1Current(cur1);
      //_protocol.SetLaser2Current(cur1);
      //_protocol.SetChannel1Offset(offset1);
      //_protocol.SetChannel2Offset(offset2);
      //_protocol.SetChannel1Gain(gain1);
      //_protocol.SetChannel1Gain(gain2);

      //btnScript.IsChecked = false;
      //btnScope.IsEnabled = btnDetect.IsEnabled =
      //btnSim.IsEnabled = cbSwap.IsEnabled = true;
      //tbT0_l.IsEnabled = tbT0_h.IsEnabled = tbT1_l.IsEnabled = tbT1_h.IsEnabled = true;
      //btnStart.IsEnabled = btnScript.IsEnabled = true;
    }

    private void executeScript(string filename, List<TestParam> li)
    {
      uint cur1 = laserG1.Value, cur2 = laserG2.Value;
      uint offset1 = Offset1.Value, offset2 = Offset2.Value;
      uint gain1 = Gain1.Value, gain2 = Gain2.Value;
      int i = 0;

      _protocol.CalMode = true; ;
      foreach (TestParam param in li)
      {
        _protocol.OpenArchiver(filename + "." + i.ToString(), param);

        //uint samples = (uint)(Settings.Default.adcKHz * param.time);   // TestParam.Time is in ms
        uint samples = (uint)(_dataHeader.ADCFreqKHz * param.time);   // TestParam.Time is in ms

        //_protocol.PacketsToAcquire = (samples + 511) / 512;  // round up

        //changeLaser1Current(param.current1);
        //changeChannel1Offset(param.offset1);
        //changeChannel1Gain(param.gain1);
        //Thread.Sleep(10);
        //changeLaser2Current(param.current2);
        //changeChannel2Offset(param.offset2);
        //changeChannel2Gain(param.gain2);

        _protocol.loadTestParam(param);

        i++;
        Dispatcher.Invoke(new Action(() =>
        {
          laserG1.Value = param.current1;
          laserG2.Value = param.current2;
          Offset1.Value = param.offset1;
          Offset2.Value = param.offset2;
          Gain1.Value = param.gain1;
          Gain2.Value = param.gain2;
          btnScript.Content = "Line " + i.ToString();
          startAcquisition(true);
        }
        ));
        _evScriptLine.WaitOne(); // 2 * (int)param.time);
        Dispatcher.Invoke(new Action(() =>
        {
          startAcquisition(false);
        }
        ));
        _protocol.CloseArchiver(16 + samples * 4);   // each sample is a pair of 2 U16
      }  // for each l;ine
      _protocol.CalMode = false; ;

      //restore
      _protocol.SetLaser1Current(cur1);
      _protocol.SetLaser2Current(cur2);
      _protocol.SetChannel1Offset(offset1);
      _protocol.SetChannel2Offset(offset2);
      _protocol.SetChannel1Gain(gain1);
      _protocol.SetChannel2Gain(gain2);

      Dispatcher.Invoke(new Action(() =>
      {
        laserG1.Value = cur1;
        laserG2.Value = cur2;
        Offset1.Value = offset1;
        Offset2.Value = offset2;
        Gain1.Value = gain1;
        Gain2.Value = gain2;

        btnScript.IsChecked = false;
        btnScope.IsEnabled = btnDetect.IsEnabled =
        btnSim.IsEnabled = true;
        tbT0_l.IsEnabled = tbT0_h.IsEnabled = tbT1_l.IsEnabled = tbT1_h.IsEnabled = true;
        btnStart.IsEnabled = btnScript.IsEnabled = true;
        btnScript.Content = "Script";

        compressData(BaseFolder + @"Data\", filename, i);
        System.Windows.MessageBox.Show("Script finished", "");
      }));
    }

    // Compress collected script data to a zip file
    private void compressData(string folder, string fname, int n)   // fname has no extension
    {
      FolderBrowserDialog dlg = new FolderBrowserDialog();

      if (dlg.ShowDialog() == System.Windows.Forms.DialogResult.OK)
      {
        string dir = dlg.SelectedPath + "\\";

        //using (ZipArchive archive = ZipFile.Open(dir + fname + ".zip", ZipArchiveMode.Update))
        //{
        //  for (int i = 0; i < n; i++)
        //  {
        //    string data_file = folder + fname + "." + i.ToString();
        //    archive.CreateEntryFromFile(data_file, data_file);
        //  }
        //}
        ////File.Move(folder + fname + ".zip", dir + @"\" + fname + ".zip");
        using (ZipStorer zip = ZipStorer.Create(dir + fname + ".zip"))
        {
          for (int i = 0; i < n; i++)
          {
            string data_file = fname + "." + i.ToString();
            string full_path = folder + data_file;
            if (File.Exists(full_path))
              zip.AddFile(ZipStorer.Compression.Store, folder + data_file, data_file);
          }
        }

      }

    }

    /// <summary>
    /// AFter auto calibration, set threshold according result
    /// </summary>
    /// <param name="r"></param>
    private void adJustThresholdsPerCalibration(CalResult r)
    {
      uint b0 = (uint)r.bright0 * 256, b1 = (uint)r.bright1 * 256;
      uint d0 = (uint)r.dark0 * 256, d1 = (uint)r.dark1 * 256;

      UInt16 val = (UInt16)(d0 + (b0 - d0) / 3);
      tbT0_l.Text = string.Format("{0}", val);
      setThreshold(CleanThreshold_e.CH0_T_L, val);

      val = (UInt16)(b0 - (b0 - d0) / 3);
      tbT0_h.Text = string.Format("{0}", val);
      setThreshold(CleanThreshold_e.CH0_T_H, val);

      val = (UInt16)(d1 + (b1 - d1) / 3);
      tbT1_l.Text = string.Format("{0}", val);
      setThreshold(CleanThreshold_e.CH1_T_L, val);

      val = (UInt16)(b1 - (b1 - d1) / 3);
      tbT1_h.Text = string.Format("{0}", val);
      setThreshold(CleanThreshold_e.CH1_T_H, val);
    }

    // Handler for receiving auto CAL result
    private void onCalibration(CalResult r)
    {
      //if (r.isFinal())
      {
        Dispatcher.Invoke(new Action(() =>
        {
          laserG1.Value = (uint)r.current0;
          laserG2.Value = (uint)r.current1;

          Offset1.Value = (uint)r.offset0;
          Offset2.Value = (uint)r.offset1;

          ScopeView.displayCal(r);
          if ((r.flags & 0x80) != 0)
          {

            adJustThresholdsPerCalibration(r);
            //_protocol.startAutoCal(null);
            _protocol.calibrationDone -= onCalibration;
            _autoCal = false;
            String msg = String.Format("Currents = {0}, {1}.\n Offset = {2}, {3}\nLevel0=[{4}, {5}], Level1=[{6}, {7}].",
              (uint)r.current0, (uint)r.current1, (uint)r.offset0, (uint)r.offset1,
              (uint)r.bright0, (uint)r.dark0, (uint)r.bright1, (uint)r.dark1);
            String title = (3 == (r.flags & 3)) ? "Calibrated" : "CAL imcompleted";
            System.Windows.MessageBox.Show(msg, title);
            btnCal.IsChecked = false;
            btnScope.IsEnabled = btnDetect.IsEnabled =
            btnSim.IsEnabled = true;
            tbT0_l.IsEnabled = tbT0_h.IsEnabled = tbT1_l.IsEnabled = tbT1_h.IsEnabled = true;
            btnStart.IsEnabled = btnScript.IsEnabled = true;
          }

        }));
      }
    }
    /// <summary>
    /// Auto calibration BUTTON
    /// </summary>
    /// <param name="sender"></param>
    /// <param name="e"></param>
    private void btnCal_Click(object sender, RoutedEventArgs e)
    {
      startAcquisition(false);
      _protocol.CloseArchiver();
      if (!_autoCal)
      {
        btnCal.IsChecked = true;
        btnScope.IsEnabled = btnDetect.IsEnabled =
        btnSim.IsEnabled = false;
        tbT0_l.IsEnabled = tbT0_h.IsEnabled = tbT1_l.IsEnabled = tbT1_h.IsEnabled = false;
        btnStart.IsEnabled = btnScript.IsEnabled = false;
        _protocol.calibrationDone += onCalibration;
        ScopeView.SetMode(ScopeMode.CAL_MODE);
        _protocol.startAutoCal(_calParam);
      }
      else
      {
        btnCal.IsChecked = false;
        _protocol.startAutoCal(null);
        _protocol.calibrationDone -= onCalibration;
        btnScope.IsEnabled = btnDetect.IsEnabled =
        btnSim.IsEnabled = true;
        tbT0_l.IsEnabled = tbT0_h.IsEnabled = tbT1_l.IsEnabled = tbT1_h.IsEnabled = true;
        btnStart.IsEnabled = btnScript.IsEnabled = true;
        ScopeView.SetMode(ScopeMode.LIFE_MODE);
      }
      _autoCal = !_autoCal;
    }

    // PGA gain
    private void cbPgaA_SelectionChanged(object sender, SelectionChangedEventArgs e)
    {
      _protocol.setPga(0, (byte)cbPgaA.SelectedIndex);
    }

    private void cbPgaB_SelectionChanged(object sender, SelectionChangedEventArgs e)
    {
      _protocol.setPga(1, (byte)cbPgaB.SelectedIndex);
    }

    private void Offset1_Loaded(object sender, RoutedEventArgs e)
    {

    }

    private void cbDataSrc_SelectionChanged(object sender, SelectionChangedEventArgs e)
    {
      _protocol.ResetPacketEvent();

      _protocol.selectDataSource((byte)cbDataSrc.SelectedIndex);

      if (ScopeActive)
        _protocol.PacketReceived += ScopeView.PacketHandler;
      else // detected view active
      {
        if (0 == cbDataSrc.SelectedIndex)
          _protocol.PacketReceived += DetectView.PacketHandler;
        else
          _protocol.PacketReceived += DetectView.CleanPacketHandler;
      }
    }  // cbDataSrc_SelectionChanged
  }  // mainWindow

  public class VisibilityToCheckedConverter : IValueConverter
  {
    public object Convert(object value, Type targetType, object parameter, System.Globalization.CultureInfo culture)
    {
      return ((Visibility)value) == Visibility.Visible;
    }

    public object ConvertBack(object value, Type targetType, object parameter, System.Globalization.CultureInfo culture)
    {
      return ((bool)value) ? Visibility.Visible : Visibility.Collapsed;
    }
  }

  [ValueConversion(typeof(string), typeof(string))]
  public class RatioConverter : MarkupExtension, IValueConverter
  {
    private static RatioConverter _instance;

    public RatioConverter() { }

    public object Convert(object value, Type targetType, object parameter, CultureInfo culture)
    { // do not let the culture default to local to prevent variable outcome re decimal syntax
      double size = System.Convert.ToDouble(value) * System.Convert.ToDouble(parameter, CultureInfo.InvariantCulture);
      return size.ToString("G0", CultureInfo.InvariantCulture);
    }

    public object ConvertBack(object value, Type targetType, object parameter, CultureInfo culture)
    { // read only converter...
      throw new NotImplementedException();
    }

    public override object ProvideValue(IServiceProvider serviceProvider)
    {
      return _instance ?? (_instance = new RatioConverter());
    }

  }

}

