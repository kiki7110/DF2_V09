using DocumentFormat.OpenXml.Drawing;
using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Globalization;
using System.Linq;
using System.Numerics;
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
using System.Windows.Shapes;
using System.Xml;
using static System.Runtime.InteropServices.JavaScript.JSType;

namespace FrondScope
{
  /// <summary>
  /// Interaction logic for Prompt.xaml
  /// </summary>
  public partial class Prompt : Window, IDataErrorInfo
  {
    private UIElement _parent;
    private float _offset = 0;

    string IDataErrorInfo.Error
    {
      get { return null; }
    }

    string IDataErrorInfo.this[string columnName]
    {
      get
      {
        if (columnName == "Value")
        {
          if (Value < 220 || Value > 270)
            return "Offset must be in [220 - 270]";
        }
        return null;
      }
    }

    public float Value
    {
      get { return _offset; }
      set
      {
        //if (value <0 || value > 50)
        //  throw new ArgumentException("Offset must be in [0-50]");
        _offset = value;
      }
    }

    public Prompt(UIElement parent)
    {
      _parent = parent;
      double screenWidth = System.Windows.SystemParameters.PrimaryScreenWidth;
      double screenHeight = System.Windows.SystemParameters.PrimaryScreenHeight;
      this.Left = (screenWidth / 2) - (445 / 2);
      this.Top = (screenHeight / 2) - (265 / 2);
      InitializeComponent();
      DataContext = this;
    }
    protected override void OnClosing(CancelEventArgs e)
    {
      base.OnClosing(e);
      _parent.IsEnabled = true;
      e.Cancel = false;
    }
    private void Button_Click(object sender, RoutedEventArgs e)
    {
      DetectView dv = _parent as DetectView;
      dv.setOffset(Value);
      _parent.IsEnabled = true;
      Close();
    }

    private void Window_LostFocus(object sender, RoutedEventArgs e)
    {
      Prompt prompt = sender as Prompt;

      if (prompt != null)
        prompt.Focus();
    }

    private void Window_Deactivated(object sender, EventArgs e)
    {
      Prompt prompt = sender as Prompt;

      if (prompt != null)
        prompt.Activate();
    }

    private void TextBox_PreviewTextInput(object sender, TextCompositionEventArgs e)
    {
      Regex regex = new Regex("[^0-9]+");
      e.Handled = regex.IsMatch(e.Text);
    }

    private void TextBox_KeyUp(object sender, KeyEventArgs e)
    {
      if (e.Key == Key.Enter)
      {
        DetectView dv = _parent as DetectView;
        dv.setOffset(Value);
        _parent.IsEnabled = true;
        Close();
      }
    }
  }

}
