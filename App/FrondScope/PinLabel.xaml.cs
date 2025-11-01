using System;
using
System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;
using Windows.System.UserProfile;

namespace FrondScope
{
  /// <summary>
  ///     Interaction logic for LedLightView.xaml
  /// </summary>
  public partial class PinLabel : UserControl, IComparable
  {
    #region Constructors And Destructors

    public PinLabel(DetectView view)
    {
      InitializeComponent();
      _parent = view;
      text.Content = _label = String.Empty;
      _x = 0;
      _mm = 0;
      MouseDown += new System.Windows.Input.MouseButtonEventHandler(pin_MouseDown);
      MouseUp += new System.Windows.Input.MouseButtonEventHandler(pin_MouseUp);
      MouseMove += new System.Windows.Input.MouseEventHandler(pin_MouseMove);
      MouseRightButtonDown += new MouseButtonEventHandler(pin_RightbuttonDown);
    }
    #endregion

    #region Properties
    public String Text
    {
      get
      {
        return text.Content as String;
      }
      set { text.Content = value; }
    }
    public double X
    {
      get
      {
        return _x;
      }
      set { _x = value; }
    }
    public double Mm
    {
      get
      {
        return _mm;
      }
      set { _mm = value; }
    }

    #endregion    
    public void SetRefZero(Double zero)
    {
      //_zeroX= zero;
      //Text = String.Format("{0:F1}", _mm - _zeroX);
    }
    public void pin_MouseDown(object sender, MouseButtonEventArgs e)
    {
      isdragging = true;
      //p = e.GetPosition(canvas1);
    }
    public void pin_MouseMove(object sender, MouseEventArgs e)
    {
      if (isdragging == true && e.LeftButton == MouseButtonState.Pressed)
      {
        Point pt = e.GetPosition(_parent.GetCanvas());
        if (Math.Abs(pt.X - _x) > 10.0)
        {
          _x = pt.X;
          //_mm = 0.1612 * pt.X - 2.259; // mm
          _mm = _parent.MovePin((float)_x);

          System.Diagnostics.Debug.WriteLine("P: {0}, {1}", _x, _mm);
          // //_mm = 0.1074 * _x - 1.4; 
          Text = String.Format("{0:F1}", _mm);// - _zeroX);
          Canvas.SetLeft(this, _x - 40);
          _parent.BookmarkMoved();

        }
      }
    }
    public void pin_MouseUp(object sender, MouseButtonEventArgs e)
    {
      isdragging = false;
    }
    public void pin_RightbuttonDown(object sender, MouseButtonEventArgs e)
    {
      _parent?.remove_pin(this);
    }
    private void Move(Double x)  // x is pixel loc on Canvas
    {
      PinLabel pin = new PinLabel(_parent);

      //double y = 92.0 * x - 19.9;  // y is pixel location on Canvas
    }

    public int CompareTo(object? obj)
    {
      if (obj == null) throw new ArgumentException("Object is null");

      PinLabel other = obj as PinLabel;

      if (Math.Abs(other.Mm - this.Mm) < 0.1)
        return 0;
      else
        return (other.Mm < this.Mm) ? 1 : -1;
    }

    private String _label;
    private Double _x;
    private Double _mm;
    private DetectView _parent;
    //private Double _zeroX;
    private bool isdragging = false;
  }
}