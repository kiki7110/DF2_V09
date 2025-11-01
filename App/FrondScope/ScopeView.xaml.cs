using InteractiveDataDisplay.WPF;
using System;
using System.Collections.Generic;
using System.Linq;
using System.Text;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Data;
using System.Windows.Documents;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Navigation;
using System.Windows.Shapes;
using System.ComponentModel;
//using FrondScope.Models;
//using ICG.NetCore.Utilities.Spreadsheet;
//using Microsoft.Extensions.DependencyInjection;
using System.IO;
using Path = System.IO.Path;
using System.Runtime.InteropServices;
using System.Windows.Threading;
using System.Windows.Interop;
using FrondScope;
using System.Diagnostics;
using System.Threading;
using System.Reflection;

namespace FrondScope
{

  public enum ScopeMode { NULL_MODE, LIFE_MODE, CAL_MODE}
  /// <summary>
  /// Interaction logic for ScopeView.xaml
  /// </summary>
  /// 
  public partial class ScopeView : UserControl, INotifyPropertyChanged
  {
    [DllImport(@"FrondAlg.dll", EntryPoint = "GetThreshold", CallingConvention = CallingConvention.Cdecl)]
    public static extern void GetThreshold(ref float2_t T);
    private MainWindow _wnd;

    // lg1, lg2 - waveforms. lgh, lgl - threshold. lgm - currents
    private LineGraph _lg1, _lgDark1, _lgBright1;//, _lgh, _lgl, _lgm;
    private LineGraph _lg2, _lgDark2, _lgBright2; //, _lgl2, _lgh2, _lgm2;
    private float[] _x;   // time
    private float[] _xCal, _yDark1, _yDark2, _yBright1, _yBright2;

    private List<Sample_t> _y;  // channel 0 data
    //private UInt16[] _y;
    //private float2_t _dynThresh;

    private bool _active = false;  // acquisition state
    private static readonly int DisplaySamples = 2500;
    private static readonly int SampleBufLen = 2 * 25000;  // half second each
    private int _decim;
    ScopeMode _mode = ScopeMode.NULL_MODE;
    #region optional display // display location
    private Process _process;
    private float _curRel;
    public void ChangeRelativePosition(float rPos)
    {
      Dispatcher.Invoke(new Action(() =>
      {
        lblRelPos.Content = string.Format("R: {0:F2}", rPos);
      }));
    }
    public void ChangeAbsolutePosition(float aPos, UInt32 locked)
    {
      Dispatcher.Invoke(new Action(() =>
      {
        lblAbsPos.Content = string.Format("A: {0:F2}", aPos);
      }));
    }

    #endregion optional display

    public event PropertyChangedEventHandler? PropertyChanged;
    private void NotifyPropertyChanged(string propertyName)
    {
      if (PropertyChanged != null)
      {
        PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(propertyName));
      }
    }

    public ScopeView(MainWindow window)
    {
      _wnd = window;
      //Adjustable = false;

      InitializeComponent();
      _lg1 = new LineGraph();
      _lg2 = new LineGraph();
      // thresholds
      _lgDark1 = new LineGraph();
      _lgBright1 = new LineGraph();
      _lgDark2 = new LineGraph();
      _lgBright2 = new LineGraph();

      _x = new float[DisplaySamples];
      _y = new List<Sample_t>(SampleBufLen);   // 2 channels, max samples6
      _decim = (SampleBufLen / 2) /  DisplaySamples;
      for (int i = 0; i < SampleBufLen; i++)
      {
        if (i < DisplaySamples) _x[i] = i * _decim * 0.02f;
        _y.Add(0);
      }
      plotter.IsAutoFitEnabled = false;
      plotter.IsXAxisReversed = false;
      plotter.PlotWidth = _x[DisplaySamples-1];
      plotter.PlotHeight = 66000;
      plotter.PlotOriginY = -10;

      lines.Children.Add(_lg1);

      _lg1.Stroke = new SolidColorBrush(Color.FromRgb(0, 128, 0));
      _lg1.Description = String.Format("Channel 0");
      _lg1.StrokeThickness = 1;
      _lg1.Padding = new Thickness(30, 0, 0, 0);

      _lgDark1.Stroke = new SolidColorBrush(Color.FromRgb(0, 0, 255));
      _lgDark1.StrokeThickness = 2;
      _lgDark1.Padding = new Thickness(30, 0, 0, 0);
      _lgDark1.Description = String.Format("Dark 0");
      _lgBright1.Stroke = new SolidColorBrush(Color.FromRgb(255, 0, 0));
      _lgBright1.StrokeThickness = 2;
      _lgBright1.Padding = new Thickness(30, 0, 0, 0);
      _lgBright1.Description = String.Format("Bright 0");

      _xCal = new float[2] { 0, (DisplaySamples - 1) * _decim * 0.02f };
      _yDark1 = new float[2] { 0, 0 };
      _yBright1 = new float[2] { 0, 0 };
      _yDark2 = new float[2] { 0, 0 };
      _yBright2 = new float[2] { 0, 0 };

      //lines.Children.Add(_lg2);
      _lg2.Stroke = new SolidColorBrush(Color.FromRgb(128, 0, 0));
      _lg2.Description = String.Format("Channel 1");
      _lg2.StrokeThickness = 2;
      _lg2.Padding = new Thickness(30, 0, 0, 0);

      _lgDark2.Stroke = new SolidColorBrush(Color.FromRgb(0, 255, 0));
      _lgDark2.Description = String.Format("Dark 1");
      _lgDark2.StrokeThickness = 2;
      _lgDark2.Padding = new Thickness(30, 0, 0, 0);

      _lgBright2.Stroke = new SolidColorBrush(Color.FromRgb(0, 0, 255));
      _lgBright2.Description = String.Format("Bright 1");
      _lgBright2.StrokeThickness = 2;
      _lgBright2.Padding = new Thickness(30, 0, 0, 0);

      plotter1.IsAutoFitEnabled = false;
      plotter1.IsXAxisReversed = false;
      plotter1.PlotHeight = 66000;
      plotter1.PlotOriginY = -10;
      plotter1.PlotWidth = _x[DisplaySamples - 1];

      lines1.Children.Add(_lg2);
      _mode = ScopeMode.LIFE_MODE;

      _process = window.Processor; // new Process(window.BaseFolder);
    } //   ScopeView

    public string BuildVersion
    {
      get
      {
        return "Build: " + CompiledTime.GetBuildDateTime(Assembly.GetExecutingAssembly()).ToShortDateString();
      }
    }


    private void Window_Closed(object sender, EventArgs e)
    {
      SetMode(ScopeMode.NULL_MODE);
      _y.Clear();
    }

    public void Reset()
    {
      //lines.Children.Remove(_lg1);
      //lines1.Children.Remove(_lg2);
      for (int i = 0; i < SampleBufLen; i++)
      {
        _y[i] = 0;
      }
      //_process.Reset();
      ChangeRelativePosition(0);
      ChangeAbsolutePosition(0, 0);
    } //Reset

    public void PacketHandler(FrondPacket pa)
    {
      Sample_t[] samples = pa.Samples;

      int n = samples.Length;

      lock (_y)
      {
        _y.RemoveRange(0, n);
        _y.AddRange(samples);
      }
      //_ym1[0] = _ym1[1] = pa.Current0;
      //_ym2[0] = _ym2[1] = pa.Current1;

      Dispatcher.InvokeAsync(new Action(() =>
      {
        try {
            lock (_y)
            {
              _lg1.PlotY(_x, _y.ToArray(), 0, 2 * _decim);
              _lg2.PlotY(_x, _y.ToArray(), 1, 2 * _decim);
            }
            //_lgm.Plot(_xh, _ym1);
            //_lgm2.Plot(_xh, _ym2);

        } // try
        catch (Exception) { }
      }), DispatcherPriority.Input); // Dispatcher
    } //PacketHandler

    // this is called within Dispatcher
    public void displayCal(CalResult r)
    {
      _yDark1[0] = _yDark1[1] = r.dark0 * 256;
      _yBright1[0] = _yBright1[1] = r.bright0 * 256;
      _yDark2[0] = _yDark2[1] = r.dark1 * 256;
      _yBright2[0] = _yBright2[1] = r.bright1 * 256;
        // save samples to file
      try
      {
        _lgDark1.Plot(_xCal, _yDark1);
        _lgBright1.Plot(_xCal, _yBright1);
        _lgDark2.Plot(_xCal, _yDark2);
        _lgBright2.Plot(_xCal, _yBright2);
      }
      catch (Exception) { }

    }
    //public void SetCh0_TH(UInt16 th)
    //{
    //  _yh1[0] = _yh1[1] = th;
    //  _lgh.Plot(_xh, _yh1);
    //}
    //public void SetCh0_TL(UInt16 th)
    //{
    //  _yl1[0] = _yl1[1] = th;
    //  _lgl.Plot(_xh, _yl1);
    //}
    //public void SetCh1_TH(UInt16 th)
    //{
    //  _yh2[0] = _yh2[1] = th;
    //  _lgh2.Plot(_xh, _yh2);
    //}
    //public void SetCh1_TL(UInt16 th)
    //{
    //  _yl2[0] = _yl2[1] = th;
    //  _lgl2.Plot(_xh, _yl2);

    //}
    public void SetMode(ScopeMode mode)
    {
      if (mode != _mode)
      { 
        lines.Children.Clear();
        lines1.Children.Clear();
        switch (mode)
        {
          case ScopeMode.LIFE_MODE:
            lines.Children.Add(_lg1);
            lines1.Children.Add(_lg2);
            break;
          case ScopeMode.CAL_MODE:
            lines.Children.Add(_lgDark1);
            lines.Children.Add(_lgBright1);
            lines1.Children.Add(_lgDark2);
            lines1.Children.Add(_lgBright2);
            break;
          default: break;
        }
        _mode = mode;
      }
    } //SetMode
    private void LayoutRoot_MouseDown(object sender, MouseButtonEventArgs e)
    {
      /* Check if it is a double click */
      if (e.ChangedButton == MouseButton.Left)
      {
        System.Diagnostics.Debug.WriteLine("Scope Click ");

        _wnd.OnClick(this);
      }
    } //LayoutRoot_MouseDown
  } // class 
} //namespace
