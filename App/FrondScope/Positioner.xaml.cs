using System;
using System.Collections.Generic;
using System.ComponentModel;
//using System.Drawing;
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

namespace FrondScope
{
  public delegate void LocationClicked(float pixel, float mm);
  /// <summary>
  /// Interaction logic for Positioner.xaml
  /// </summary>
  public partial class Positioner : UserControl, INotifyPropertyChanged
  {
    private const float RULER_MAX_MM = 300;
    private const float RULER_MIN_MM = 150;
    private const float BAR_CODE_LENGTH = 283.1f;
    private const float BASE_OFFSET_MM = 240;

    //private static System.Windows.Media.SolidColorBrush _brG = new SolidColorBrush(System.Windows.Media.Color.FromArgb(0xFF, 0x10, 0xF0, 0x10));

    private static System.Windows.Media.RadialGradientBrush _brG = new System.Windows.Media.RadialGradientBrush(Color.FromRgb(0x0, 0xff, 0), Color.FromRgb(0x0, 0x80, 0));
    private static System.Windows.Media.RadialGradientBrush _brY = new System.Windows.Media.RadialGradientBrush(Color.FromRgb(0xff, 0xff, 0), Color.FromRgb(0x80, 0x80, 0));
    private Canvas _parent;
    //private double _width;    // pixel
    private float _offsetMm = 240;
    private float pixel_per_mm;
    private float _ruler_len_mm;
    private bool _locked = false;
    private bool _zoom = false;
    private Line[] _ros;
    private Line[] _ticks;
    private Label[] _labels;

    private PointCollection _points;
    
    public event PropertyChangedEventHandler? PropertyChanged;
    public event LocationClicked? RulerClicked;
    public float Offset
    {
      get { return _offsetMm; }
      set 
      {
        _offsetMm = value;
        render();
      }
    }
    //public Canvas Parent
    //{ 
    //  get { return _parent; } 
    //  set { _parent = value; } 
    //}
    public bool Zoom
    {
      get { return _zoom; } // Math.Abs(_ruler_len_mm - RULER_MIN_MM) > 1; }
      set
      {
        _zoom = value;
        _ruler_len_mm = (value) ? RULER_MIN_MM : RULER_MAX_MM;
        render();
      }
    }
   public PointCollection PolyPoints
    {
      get { return _points; }
      set
      {
        if (_points != value)
        {
          _points = value;
          if (PropertyChanged != null)
            PropertyChanged(this, new PropertyChangedEventArgs("PolyPoints"));
        }
      }
    }

    public Positioner()
    {
        
      //_brG.Center = _brG.GradientOrigin = new System.Windows.Point(0.5, 0.5);
      //_brY.Center = _brY.GradientOrigin = _brG.Center;
      //_brG.RadiusX = _brG.RadiusY
      _points = new PointCollection();
      _ruler_len_mm = RULER_MAX_MM;
      //100,80, 120,40, 140,80, 120,120
      _points.Add(new System.Windows.Point(100, 80));
      _points.Add(new System.Windows.Point(120, 40));
      _points.Add(new System.Windows.Point(140, 80));
      _points.Add(new System.Windows.Point(120, 120));

      InitializeComponent();
      DataContext = this;
    }

    //public void Update()
    //{
    //  // Default polygon

    //  // draw the guidewire
    //  Line gw = new Line();
    //  gw.X1 = 0; gw.X2 = _width - 1;
    //  gw.Y1 = gw.Y2 = 25;
    //  gw.StrokeThickness = 25;
      
    //  LinearGradientBrush br = new LinearGradientBrush();
    //  br.StartPoint = new System.Windows.Point(0.5, 0);
    //  br.EndPoint = new System.Windows.Point(0.5, 1);
    //  br.GradientStops.Add(new GradientStop(System.Windows.Media.Color.FromRgb(0x46, 0x48, 0x46), 0.0));
    //  br.GradientStops.Add(new GradientStop(System.Windows.Media.Color.FromRgb(0x8d, 0x91, 0x8d), 0.5));
    //  br.GradientStops.Add(new GradientStop(System.Windows.Media.Color.FromRgb(0x46, 0x48, 0x46), 1));
    //  //ImageBrush br = new ImageBrush(new BitmapImage(new Uri(@"./Cable.jpg", UriKind.Relative)));
    //  gw.Stroke = br;
    //  canvas.Children.Add(gw);
    //}

    /// <summary>
    /// Draw ruler
    /// </summary>
    private void drawRuler()
    {
      //int nLines = (int)(_offsetMm + RULER_MAX_MM + 1);
      int nLines = (int)( _ruler_len_mm);
      int x;
      _ticks = new Line[nLines];

      System.Windows.Shapes.Rectangle r = new System.Windows.Shapes.Rectangle();

      r.Stroke = System.Windows.Media.Brushes.Black;
      r.StrokeThickness = 1;
      r.Fill = System.Windows.Media.Brushes.WhiteSmoke;
      r.Width = this.ActualWidth;
      r.Height = 80;
      canvas.Children.Add(r);

      Canvas.SetTop(r, 120);

      for (int i = 0; i < nLines; i++)
      {
        _ticks[i] = new Line();
        x = i; // - (int)_offsetMm;

        //_ticks[i].X1 = _ticks[i].X2 = (x + _offsetMm) * pixel_per_mm;
        _ticks[i].X1 = _ticks[i].X2 = x * pixel_per_mm;
        _ticks[i].Y1 = 120;
        _ticks[i].StrokeThickness = 2;

        if (x % 10 == 0)
        {
          _ticks[i].Y2 = 150;
        }
        else if (x % 5 == 0)
        {
          _ticks[i].Y2 = 140;
        }
        else
        {
          _ticks[i].Y2 = 130;
        }

        //if (x == 0)
        //{
        //  _ticks[i].Stroke = System.Windows.Media.Brushes.Red;
        //  _ticks[i].Y2 = 200;

        //}
        //else
        {
          _ticks[i].Stroke = System.Windows.Media.Brushes.Black;
        }

        canvas.Children.Add(_ticks[i]);

      }

    }

    private void drawLabels()
    {
      //int n = (int)(_offsetMm + RULER_MAX_MM) / 10;
      int n = (int)(_ruler_len_mm / 10);
      int start, x;
      double fontsize, shift;

      _labels = new Label[n];

      start = 0; // -10 * (int)Math.Floor(_offsetMm/10);  // in mm

      //Canvas.SetTop(r, 120);
      if (_zoom)
      {
        fontsize = 16; shift = 1;
      }
      else
        fontsize = 12; shift = 1.2;
      for (int i = 0; i < n; i++)
      {
        _labels[i] = new Label();
        _labels[i].Foreground = System.Windows.Media.Brushes.Black;
        _labels[i].Background = null;
        x = start +i * 10;
        _labels[i].FontSize = fontsize;
        if (0 == (x %50))
        {
          _labels[i].Content = (x / 10).ToString("F0") + " CM";
          _labels[i].FontWeight = FontWeights.Bold;
        }
        else
          _labels[i].Content = (x / 10).ToString("F0");

        canvas.Children.Add(_labels[i]);
        Canvas.SetTop(_labels[i], 150);
        //Canvas.SetLeft(_labels[i], (x + _offsetMm - 1.2) * pixel_per_mm);
        Canvas.SetLeft(_labels[i], (x - shift) * pixel_per_mm);

      }

    }


    private void drawRoMarkers()
    {
      //double[] loc = new double[6] { _offsetMm, _offsetMm+25, _offsetMm + 35, _offsetMm + 45, _offsetMm + 55, _offsetMm + 65 };
      float[] loc = new float[6] { 0, 50, 60, 70, 80, 90 };

      _ros = new Line[6];

      // Guidewire
      Line gw = new Line();
      //gw.X1 = 0; gw.X2 = (290 + _offsetMm)* pixel_per_mm;
      gw.X1 = 0; gw.X2 = _ruler_len_mm * pixel_per_mm;     
      gw.Y1 = gw.Y2 = 20;
      gw.StrokeThickness = 40;

      //LinearGradientBrush br = new LinearGradientBrush();
      //br.StartPoint = new Point(0.5, 0);
      //br.EndPoint = new Point(0.5, 1);
      //br.GradientStops.Add(new GradientStop(Color.FromRgb(0x46, 0x48, 0x46), 0.0));
      //br.GradientStops.Add(new GradientStop(Color.FromRgb(0x8d, 0x91, 0x8d), 0.5));
      //br.GradientStops.Add(new GradientStop(Color.FromRgb(0x46, 0x48, 0x46), 1));
      gw.Stroke = new ImageBrush(new BitmapImage(new Uri(@"./Cable.jpg", UriKind.Relative))); 
      canvas.Children.Add(gw);

      // RO markers
      LinearGradientBrush br = new LinearGradientBrush();
      br.StartPoint = new System.Windows.Point(0.5, 0);
      br.EndPoint = new System.Windows.Point(0.5, 1);
      br.GradientStops.Add(new GradientStop(System.Windows.Media.Color.FromRgb(0x20, 0x20, 0x30), 0.0));
      br.GradientStops.Add(new GradientStop(System.Windows.Media.Color.FromRgb(0x66, 0x68, 0x46), 0.5));
      br.GradientStops.Add(new GradientStop(System.Windows.Media.Color.FromRgb(0x20, 0x20, 0x30), 1));

      for (int i = 0; i < 6; i++)
      {
        _ros[i] = new Line();
        _ros[i].StrokeThickness = 40;
        _ros[i].Stroke = br;
        _ros[i].X1 = loc[i] * pixel_per_mm;
        if (i == 0)
          _ros[0].X2 = 30 * pixel_per_mm ;  // 5mm
        else
          _ros[i].X2 = _ros[i].X1 + pixel_per_mm * 2;  // 5mm
        _ros[i].Y1 = _ros[i].Y2 = 20;
        canvas.Children.Add(_ros[i]);
      }
    }


    private void UserControl_Loaded(object sender, RoutedEventArgs e)
    {
      render();
    }

    private void render()
    {
      //pixel_per_mm = canvas.ActualWidth / (_offsetMm + RULER_MAX_MM);
      pixel_per_mm = (float)canvas.ActualWidth / _ruler_len_mm;
      drawRoMarkers();
      drawRuler();
      drawLabels();
      PointCollection points = new PointCollection();
      //points.Add(new System.Windows.Point((_offsetMm + 285) * pixel_per_mm, 80));
      //points.Add(new System.Windows.Point((_offsetMm + 287.5) * pixel_per_mm, 40));
      //points.Add(new System.Windows.Point((_offsetMm + 290) * pixel_per_mm, 80));
      //points.Add(new System.Windows.Point((_offsetMm + 287.5) * pixel_per_mm, 120));

      points.Add(new System.Windows.Point( _ruler_len_mm * pixel_per_mm, 80));
      points.Add(new System.Windows.Point((_ruler_len_mm + 2.5) * pixel_per_mm, 40));
      points.Add(new System.Windows.Point((_ruler_len_mm + 5) * pixel_per_mm, 80));
      points.Add(new System.Windows.Point((_ruler_len_mm + 2.5) * pixel_per_mm, 120));
      arrow.Fill = null;

      PolyPoints = points;
    }

    private void UserControl_MouseLeftButtonDown(object sender, MouseButtonEventArgs e)
    {

    }

    private void UserControl_MouseLeftButtonUp(object sender, MouseButtonEventArgs e)
    {
      System.Windows.Point pt = e.GetPosition(this);

      float x = (float)pt.X / pixel_per_mm;// - _offsetMm;

      System.Diagnostics.Debug.WriteLine("R: {0}, {1}", pt.X, x);

      //DisplayLocation(x, true);
      RulerClicked?.Invoke((float)pt.X, x);
    }

    public float pixelToMm(float x)
    {
      return x / pixel_per_mm; // - _offsetMm;
    }
    public float mmToPixel(float x)
    {
      //return (x + _offsetMm) *  pixel_per_mm;
      return (x  * pixel_per_mm);
    }

    /// <summary>
    /// x is barcode detected value
    /// </summary>
    /// <param name="x"></param>
    /// <param name="locked"></param>
    public float DisplayLocation(float bar_x, bool locked)
    {
      DataContext = this;

      // translate barcode distance to 'distance to 1st RO'
      float x = (float)((BAR_CODE_LENGTH - bar_x) + (_offsetMm -240) - 2.5); // + _offsetMm);  // 2.5 is half width of the polygon

      PolyPoints = new PointCollection(new System.Windows.Point[4] 
        {
          new System.Windows.Point((x) * pixel_per_mm, 80),
          new System.Windows.Point((x + 2.5) * pixel_per_mm, 40),
          new System.Windows.Point((x + 5) * pixel_per_mm, 80),
          new  System.Windows.Point((x + 2.5) * pixel_per_mm, 120)
        }
      );

      if (locked != _locked)
      {
        arrow.Fill = (locked) ? _brG : _brY; // System.Windows.Media.Brushes.Yellow;
        _locked = locked;
      }
      return (float)(BAR_CODE_LENGTH - bar_x);

    }

    private void UserControl_MouseDown(object sender, MouseButtonEventArgs e)
    {

    }
  }
}