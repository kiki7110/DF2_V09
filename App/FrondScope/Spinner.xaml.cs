using System;
using System.Collections.Generic;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;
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
  public delegate void ValueChanged(uint val);
  /// <summary>
  /// Interaction logic for Spinner.xaml
  /// </summary>
  public partial class Spinner : UserControl
  {
    private MainWindow _wnd;
    private uint _max, _min, _val = 0;

    public event ValueChanged OnValueChanged;
    public uint Min
    {
      get { return _min; } set { _min = value; }
    }
    public uint Max
    {
      get { return _max; }
      set { _max = value; }
    }
    public uint Value
    {
      get { return (uint)_val; }
      set
      {
        _val = value;
        Dispatcher.Invoke(new Action(() =>
        {
          tbValue.Text = _val.ToString();
        }));
      }        
    }
    public String Display
    {
      get { return lbl.Content as String; }
      set { lbl.Content = value; }
    }
    public Spinner()
    {
      InitializeComponent();
      _wnd = (MainWindow)Application.Current.MainWindow;
    }

    private void TextBox_KeyDown(object sender, KeyEventArgs e)
    {
      if (e.Key == Key.Enter) 
      {
        uint n;
        if (uint.TryParse(tbValue.Text, out n) && (n >= _min) && (n <= _max))
        {
          _val = n;
          fireValueChange();
        }
        else
        {
          tbValue.Text = _val.ToString();
        }
      }
    }
    private void NumberValidationTextBox(object sender, TextCompositionEventArgs e)
    {
      Regex regex = new Regex("[^0-9]+");
      e.Handled = regex.IsMatch(e.Text);
    }

    private void Button_Click(object sender, RoutedEventArgs e)
    {
      if (_val < _max)
      {
        _val++;
        fireValueChange();
      }
    }

    private void Button_Click_1(object sender, RoutedEventArgs e)
    {
      if (_val > _min)
      {
        _val--;
        fireValueChange();
      }
    }

    private void fireValueChange()
    {
      tbValue.Text = _val.ToString();
      OnValueChanged?.Invoke(_val);
    }
  }
}
