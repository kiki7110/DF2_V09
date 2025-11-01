using System;
using System.Collections.Generic;
using System.Collections.ObjectModel;
using System.ComponentModel;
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
using System.Windows.Threading;
using System.Configuration;
using System.Timers;
using System.IO;
using System.Runtime.InteropServices;
using System.Diagnostics;
using static System.Net.Mime.MediaTypeNames;
using Windows.Devices.Radios;
using System.Collections;
using System.Reflection;

namespace FrondScope
{
  //using Settings = FrondScope.Properties.Settings;
  public delegate void DisplayLocation(float abs);  // text display

  public partial class DetectView : UserControl, INotifyPropertyChanged
  {
    private MainWindow _wnd;

    private Process _process;
    //private System.Windows.Point pnt1, pnt2;
    ///private double _zeroX;
    public PointCollection myPointCollection { get; set; }
    private DateTime _lastClick;
    private bool _inDoubleClick;
    //private TimeSpan _doubleClickMaxTime;
    private Timer _clickTimer;
    private float _curPosition; //, _curRel;
    private float _offset = 0;
    private bool _inject;
    private bool _refSet;
    private DisplayLocation _dispDelegate;
    List<PinLabel> _pins = new List<PinLabel>();
    List<LineLabel> _lb = new List<LineLabel>();

    SolidColorBrush lockedBrush = (SolidColorBrush)new BrushConverter().ConvertFrom("#FF10F010");

    SolidColorBrush unlockedBrush = new SolidColorBrush(Colors.Yellow);

    // Zoom settings
    Double _lenRadius;
    Double _zoomFactor;
    Double _zoomMin;
    Double _zoomMax;

    //float _startOffset;
    public string BuildVersion
    {
      get
      {
        return "Build:" + CompiledTime.GetBuildDateTime(Assembly.GetExecutingAssembly()).ToShortDateString();
      }
    }
   public string HelpContent
    {
      get { return (string)lblHelp.Content; }
      set { lblHelp.Content = value; }
    }
    public bool InjectMode
    {
      get { return _inject; }
      set { _inject = value; }
    }
    public event PropertyChangedEventHandler? PropertyChanged;
    private void NotifyPropertyChanged(string propertyName)
    {
      if (PropertyChanged != null)
      {
        PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(propertyName));
      }
    }

    public DetectView(MainWindow window)
    {
      //InActive = false;
      //_startOffset = 0;
      _wnd = window;
      myPointCollection = new PointCollection
        {
            new System.Windows.Point(0, 665),
            new System.Windows.Point(20, 665),
            new System.Windows.Point(0, 725)
        };
      //pnt1 = new System.Windows.Point(100, 0);
      //pnt2 = new System.Windows.Point(0, 800);
      // _zeroX = 0;
      _curPosition = 0; // _curRel = 0;
      _refSet = _inject = false;
      //
      _lenRadius = Settings.Default.LensSize;
      _zoomFactor = Settings.Default.ZoomFactor;
      _zoomMin = Settings.Default.ZoomMin;
      _zoomMax = Settings.Default.ZoomMax;

      InitializeComponent();
      DataContext = this;

      //_doubleClickMaxTime = TimeSpan.FromMilliseconds(System.Windows.Forms.SystemInformation.DoubleClickTime);

      _clickTimer = new Timer();
      _clickTimer.Interval = System.Windows.Forms.SystemInformation.DoubleClickTime;
      _clickTimer.Elapsed += ClickTimer_Tick;

      //_singleClickAction = () => { _wnd.ToggleAcquisition(); };
      //_doubleClickAction = () => MessageBox.Show("Double clicked");

      _dispDelegate = dispLocationOnly;

      _process = window.Processor; // new Process(window.BaseFolder);
      _process.relLocationChanged += this.ChangeRelativePosition;
      _process.absLocationChanged += this.ChangeAbsolutePosition;

      lens.ZoomFactor = _zoomFactor;
      lens.Radius = 0;
      lens.Stroke = new SolidColorBrush(Color.FromArgb(0, 0, 0, 0));
    }
    public void setOffset(float v)
    {
      if (v > 220 && v < 270)
      {
        ruler.Offset = v; // _startOffset = v;
        _offset = v - 240;
        //while (_lb.Count > 0)
        //{
        //  canvus.Children.Remove(_lb[0]);
        //  _lb.Remove(_lb[0]);
        //}

        for (int i = 0; i < _pins.Count; i++) 
        {
          _pins[i].X = ruler.mmToPixel((float)_pins[i].Mm);
          Canvas.SetLeft(_pins[i], _pins[i].X - 40);
        }
        upDateBookmarks();
      }
    }

    private void ClickTimer_Tick(object sender, EventArgs e)
    {
      // Clear double click watcher and timer
      _inDoubleClick = false;
      _clickTimer.Stop();

      if (!_inject)
      {
        Dispatcher.Invoke(new Action(() =>
        {
          _wnd.OnClick(this);
        }
        ));

        //_singleClickAction();
      }
    }

    public void EndProcessing()
    {
      _process.End();
    }
    public void ResetProcessing()
    {
      // _zeroX = 0;
      _refSet = false;
      _process.Reset();
      ChangeAbsolutePosition(29, 0);
      ChangeRelativePosition(0.0f);
    }
    public void PacketHandler(FrondPacket pa)
    {
      _process.OnPacket(pa);
    }

    public void CleanPacketHandler(FrondPacket pa)
    {
      Sample_t[] sampleArray = pa.Samples;
      _process.OnCleanSample(sampleArray, FrondPacket.DefaultSamples);
    }

    /// <summary>
    /// 'position' : x = relative, y = absolute (mm)
    /// </summary>
    /// <param name="x"></param>
    public void ChangeRelativePosition(float rel)
    {
      /*rel = Math.Max(rel, 0);
      {
        double newRel = 6.20333F * rel + 0.83933f; // 9.305 * rel + 1.259;  // 10.0f + 1840.0f * rel / 200.0f; 
        _curRel = rel;
        Dispatcher.Invoke(new Action(() =>
        {
          //System.Diagnostics.Debug.WriteLine("{0:F2}", x.x);
          DataContext = null;
          RelPos.X1 = RelPos.X2 = newRel;

          txtRel.Content = String.Format("{0:F2}", rel);

          //txtPos.Content = String.Format("Location@ {0:F2}", pos);
          //if (_refSet)
          ////zero.X1 = zero.X2 = newx;(pos - _zeroX)
          //if (_showRelative)
          //  txtRel.Content = String.Format("Relative = {0:F2}", rel);
          DataContext = this;
        }
        ));
      }*/
    }
    public void ChangeAbsolutePosition(float pos, UInt32 lockCnt)
    {
      //_curPosition = pos;
      pos = Math.Min(290, Math.Max(pos, 0));
      {
        //double newx = 6.20333F * pos + 0.83933f; // 9.305 * pos + 1.259; // 1.0f + 1840.0f * pos / 200.0f; 
        Dispatcher.Invoke(new Action(() =>
        {
          //System.Diagnostics.Debug.WriteLine("{0:F2}", x.x);
          DataContext = null;

          //position.Fill = (lockCnt >= _wnd.LockCnt) ? lockedBrush : unlockedBrush;

          //System.Windows.Point p0 = new System.Windows.Point(Math.Max(Math.Min(1836, newx - 20), 0), 660);
          //System.Windows.Point p1 = new System.Windows.Point(Math.Max(0, Math.Min(1836, newx + 20)), 660);
          //System.Windows.Point p2 = new System.Windows.Point(Math.Max(Math.Min(newx, 1836), 0), 710);

          //myPointCollection[0] = p0;
          //myPointCollection[1] = p1;
          //myPointCollection[2] = p2;


          _curPosition = ruler.DisplayLocation( pos, (lockCnt >= _wnd.LockCnt));
          _dispDelegate(_curPosition);
          //txtPos.Content = String.Format("Location@ {0:F2}", pos);
          //if (_refSet)
          ////zero.X1 = zero.X2 = newx;(pos - _zeroX)
          //if (_showRelative)
          //  txtRel.Content = String.Format("Relative = {0:F2}", rel);
          DataContext = this;
        }
        ));
      }
    }

    private void canvus_Loaded(object sender, RoutedEventArgs e)
    {
      ChangeRelativePosition(0.0f);
      ChangeAbsolutePosition(290, 0); // -1* _startOffset, 0);
    }

    //private void ruler_MouseDown(object sender, MouseButtonEventArgs e)
    //{
    //  System.Windows.Point p = e.GetPosition(this);

    //  _zeroX = (p.X - 11) * 30 / 1837;
    //  Dispatcher.Invoke(new Action(() =>
    //  {
    //    zero.X1 = zero.X2 = p.X;
    //  }));
    //  //ChangePosition(new float2_t((float)_zeroX, 0));
    //}

    private void canvus_MouseDown(object sender, MouseButtonEventArgs e)
    {
      ///* Check if it is a double click */
      //if (e.ChangedButton == MouseButton.Left)
      //{
      //  System.Windows.Point pt = e.GetPosition(this);
      //  //Debug.WriteLine("C: {0}", pt.X);

      //  if (e.ClickCount == 2)  //set reference point
      //  {
      //    _clickTimer.Stop();

      //    System.Windows.Point p = e.GetPosition(this);

      //    //do double click actions
      //    //System.Diagnostics.Debug.WriteLine("Preview double");
      //    _zeroX =  _curPosition;

      //    // max width is 30cm, location is in mm
      //    //float scrnX = 11.0f + (_curPosition / 300.0f) * 1837.0f;
      //    float scrnX = 6.20333F * _curPosition + 0.83933f;
      //    //float scrnX = 9.305F * _curPosition + 1.259F;
      //    lock (_dispDelegate)
      //    {
      //      _dispDelegate = dispLocationsAndDistance;
      //    }
      //    //_zeroX = (p.X - 11) * 30 / 1837;
      //    Dispatcher.Invoke(new Action(() =>
      //    {
      //      zero.X1 = zero.X2 = scrnX;
      //    }));
      //    //ChangeAbsolutePosition(_curPosition);
      //  }
      //  else
      //  {
      //    _clickTimer.Start();
      //    //  //System.Diagnostics.Debug.WriteLine("Preview single");
      //    //  //do single click actions
      //  }
        e.Handled = true;
      //}
    }

    private void Window_Closed(object sender, EventArgs e)
    {
      _process.End();
    }

    #region DISPLAY_DELEGATES
    // only display absolute 
    //  display absolute and distance to ref
    private void dispLocationOnly(float x_abs)   // x_abs is in mm
    {
      if ((x_abs > 0) && (x_abs < 283.1))
      {
        x_abs += _offset;
        txtPos.Content = String.Format("{0:F1}", x_abs); // _startOffset + x_abs) : "N/A";
      }
      else
        txtPos.Content = "________";
    }
    // only display absolute, relative, and distance to ref. 
    //private void dispLocationsAndDistance(float x_abs)
    //{
    //  //// absolute and relative
    //  //txtPos.Content = (x_abs > 0) ? String.Format("{0:F1}", _startOffset + x_abs): "N/A";
      
    //  //// distance to reference
    //  //txtDist.Content = String.Format("Distance = {0:F2} mm", x_abs - _zeroX);
    //}
    #endregion DISPLAY_DELEGATES

    private void ruler_MouseLeftButtonDown(object sender, MouseButtonEventArgs e)
    {
      //System.Windows.Point pt = e.GetPosition(this);

      ////double loc = 0.1074 * pt.X - 1.4; // mm
      //double loc =  0.1612 * pt.X - 2.259; // mm
      //Debug.WriteLine("{0:F} - {1:F}", pt.X, loc);
      //if (_pins.Count < 3)
      //{
      //  PinLabel pin = new PinLabel(this);
      //  pin.X = pt.X;
      //  pin.Mm = loc;
      //  pin.Text = String.Format("{0:F1}", _startOffset + pin.Mm - _zeroX);


      //  _pins.Add(pin);
      //  canvus.Children.Add(pin);
      //  Canvas.SetLeft(pin, pt.X - 50);
      //  Canvas.SetBottom(pin, 158);

      //  //if (_pins.Count > 2)
      //  //  AddMarkerDistance();
      //  upDateBookmarks();
      //}
    }

    private void setPin(float pixel, float mm)
    {
      if (_pins?.Count < 3)
      {
        PinLabel pin = new PinLabel(this);
        pin.X = pixel;
        pin.Mm = mm;
        pin.Text = String.Format("{0:F1}", mm); // _startOffset + mm); // - _zeroX);

        _pins.Add(pin);
        canvus.Children.Add(pin);
        Canvas.SetLeft(pin, pixel - 40);
        Canvas.SetBottom(pin, 80);
        upDateBookmarks();

      }
    }
    //private void AddMarkerDistance()
    //{
    //  double x1 = Math.Min(_pins[0].X, _pins[1].X) , x2 = Math.Max(_pins[0].X, _pins[1].X);

    //  _lb.Width = x2 - x1;
    //  //_lb.line.X1 = x1;
    //  _lb.line.X2 = x2 - 10;
    //  _lb.Text.Text = string.Format("{0:F1}", Math.Abs(_pins[0].Mm - _pins[1].Mm));
    //  canvus.Children.Add(_lb);
    //  Canvas.SetLeft(_lb, x1-10);
    //  Canvas.SetBottom(_lb, 205);

    //}
    public void remove_pin(PinLabel pin)
    {
      //canvus.Children.Remove(_lb);
      canvus.Children.Remove(pin);
      _pins.Remove(pin);
      //if (_pins.Count > 1)
        upDateBookmarks();
    }

    public void BookmarkMoved()
    {
      //if (_pins.Count > 1)
      {
        upDateBookmarks();
        //double x1 = Math.Min(_pins[0].X, _pins[1].X), x2 = Math.Max(_pins[0].X, _pins[1].X);

        ////_lb.line.X1 = x1;
        //_lb.Width = x2 - x1;
        //_lb.line.X2 = x2 - 10;
        //_lb.Text.Text = string.Format("{0:F1}", Math.Abs(_pins[0].Mm - _pins[1].Mm));
        //Canvas.SetLeft(_lb, x1 - 10);
        //Canvas.SetBottom(_lb, 205);
      }
    }

    private void addMeasure(int n1, int n2, Double y)
    {
      double x1 = _pins[n1].X, x2 = _pins[n2].X;

      LineLabel o = new LineLabel();
      o.Width = x2 - x1;
      o.line.X2 = x2 - 10;
      o.Text.Text = string.Format("{0:F1}", _pins[n2].Mm - _pins[n1].Mm);
      canvus.Children.Add(o);
      Canvas.SetLeft(o, x1); // - 10);
      Canvas.SetBottom(o, y);
      _lb.Add(o);
    }
    private void upDateBookmarks()
    {
      while (_lb.Count > 0)
      {
        canvus.Children.Remove(_lb[0]);
        _lb.Remove(_lb[0]);
      }
      if (_pins.Count <= 1)
        return;

      _pins.Sort();

      addMeasure(0, 1, 295);
      if (_pins.Count == 3)
      {
        addMeasure(0, 2, 265);
        addMeasure(1, 2, 235);
      }
    }
    public UIElement GetCanvas()
    {
      return canvus;
    }
    //private void ruler_MouseLeftButtonUp(object sender, MouseButtonEventArgs e)
    //{

    //}

    private void canvus_MouseWheel(object sender, MouseWheelEventArgs e)
    {
      double zoom = lens.ZoomFactor;
      if (e.Delta > 0)
        zoom += 0.25;
      else if (e.Delta < 0)
        zoom -= 0.25;

      _zoomFactor = lens.ZoomFactor = Math.Max(1.25, Math.Min(zoom, 3.0));
      //Debug.WriteLine("Z = {0}", zoom);
      lens.InvalidateVisual();
    }

    private void btnZoom_Checked(object sender, RoutedEventArgs e)
    {
      lens.Radius = _lenRadius;
      lens.ZoomFactor = _zoomFactor;
      
      btnZoom.Foreground = lens.Stroke = new SolidColorBrush(Color.FromArgb(255, 15, 240, 10));
    }

    private void btnZoom_Unchecked(object sender, RoutedEventArgs e)
    {
      lens.ZoomFactor = 1.0;
      lens.Radius = 0;
      btnZoom.Foreground = lens.Stroke = new SolidColorBrush(Color.FromArgb(0xFF, 0x8D, 0x90, 0x8D));
    }

    private void btnOffset_Click(object sender, RoutedEventArgs e)
    {
      Prompt prompt = new Prompt(this);
      prompt.Show();
      prompt.Activate();
    }

    private void btnRange_checked(object sender, RoutedEventArgs e)
    {
      btnRange.Foreground = lens.Stroke = new SolidColorBrush(Color.FromArgb(255, 15, 240, 10));
      ruler.Zoom = true;
      refreshBookMarks();
    }
    private void btnRange_unchecked(object sender, RoutedEventArgs e)
    {
      btnRange.Foreground = lens.Stroke = new SolidColorBrush(Color.FromArgb(0xFF, 0x8D, 0x90, 0x8D));
      ruler.Zoom = false;
      refreshBookMarks();
    }

    private void refreshBookMarks()
    {
      for (int i = 0; i < _pins.Count; i++)
      {
        _pins[i].X = ruler.mmToPixel((float)_pins[i].Mm);
        Canvas.SetLeft(_pins[i], _pins[i].X - 40);
      }
      upDateBookmarks();

    }
    private void UserControl_Loaded(object sender, RoutedEventArgs e)
    {
      ruler.RulerClicked += setPin;
    }

    public float MovePin(float pixel_x)
    {
      return  ruler.pixelToMm(pixel_x);
    }
    public float pixelFromMm(float mm)
    {
      return ruler.mmToPixel(mm);
    }
  }

}
