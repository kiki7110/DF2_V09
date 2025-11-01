using System;
using System.Collections.Generic;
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

namespace FrondScope
{
  /// <summary>
  /// Interaction logic for NumericSpinner.xaml
  /// </summary>
  public partial class NumericSpinner : UserControl
  {
    #region Fields

    public event EventHandler PropertyChanged;
    public event EventHandler ValueChanged;
    #endregion

    public NumericSpinner()
    {
      InitializeComponent();

      tb_main.SetBinding(TextBox.TextProperty, new Binding("Value")
      {
        ElementName = "root_numeric_spinner",
        Mode = BindingMode.TwoWay,
        UpdateSourceTrigger = UpdateSourceTrigger.PropertyChanged
      });

      DependencyPropertyDescriptor.FromProperty(ValueProperty, typeof(NumericSpinner)).AddValueChanged(this, PropertyChanged);
      DependencyPropertyDescriptor.FromProperty(ValueProperty, typeof(NumericSpinner)).AddValueChanged(this, ValueChanged);
      DependencyPropertyDescriptor.FromProperty(IntegersProperty, typeof(NumericSpinner)).AddValueChanged(this, PropertyChanged);
      DependencyPropertyDescriptor.FromProperty(MinValueProperty, typeof(NumericSpinner)).AddValueChanged(this, PropertyChanged);
      DependencyPropertyDescriptor.FromProperty(MaxValueProperty, typeof(NumericSpinner)).AddValueChanged(this, PropertyChanged);

      PropertyChanged += (x, y) => validate();
    }

    #region ValueProperty

    public readonly static DependencyProperty ValueProperty = DependencyProperty.Register(
        "Value",
        typeof(int),
        typeof(NumericSpinner),
        new PropertyMetadata(0));

    public int Value
    {
      get { return (int)GetValue(ValueProperty); }
      set
      {
        if (value < MinValue)
          value = MinValue;
        if (value > MaxValue)
          value = MaxValue;
        SetValue(ValueProperty, value);
        ValueChanged?.Invoke(this, new EventArgs());
      }
    }


    #endregion

    #region StepProperty

    public readonly static DependencyProperty StepProperty = DependencyProperty.Register(
        "Step",
        typeof(int),
        typeof(NumericSpinner),
        new PropertyMetadata(1));

    public int Step
    {
      get { return (int)GetValue(StepProperty); }
      set
      {
        SetValue(StepProperty, value);
      }
    }

    #endregion

    #region IntegersProperty

    public readonly static DependencyProperty IntegersProperty = DependencyProperty.Register(
        "Integers",
        typeof(int),
        typeof(NumericSpinner),
        new PropertyMetadata(2));

    public int Integers
    {
      get { return (int)GetValue(IntegersProperty); }
      set
      {
        SetValue(IntegersProperty, value);
      }
    }

    #endregion

    #region MinValueProperty

    public readonly static DependencyProperty MinValueProperty = DependencyProperty.Register(
        "MinValue",
        typeof(int),
        typeof(NumericSpinner),
        new PropertyMetadata(0));

    public int MinValue
    {
      get { return (int)GetValue(MinValueProperty); }
      set
      {
        if (value > MaxValue)
          MaxValue = value;
        SetValue(MinValueProperty, value);
      }
    }

    #endregion

    #region MaxValueProperty

    public readonly static DependencyProperty MaxValueProperty = DependencyProperty.Register(
        "MaxValue",
        typeof(int),
        typeof(NumericSpinner),
        new PropertyMetadata(1023));

    public int MaxValue
    {
      get { return (int)GetValue(MaxValueProperty); }
      set
      {
        if (value < MinValue)
          value = MinValue;
        SetValue(MaxValueProperty, value);
      }
    }

    #endregion

    /// <summary>
    /// Revalidate the object, whenever a value is changed...
    /// </summary>
    private void validate()
    {
      // Logically, This is not needed at all... as it's handled within other properties...
      if (MinValue > MaxValue) MinValue = MaxValue;
      if (MaxValue < MinValue) MaxValue = MinValue;
      if (Value < MinValue) Value = MinValue;
      if (Value > MaxValue) Value = MaxValue;

      //Value = int.Round(Value, Integers);
    }

    private void cmdUp_Click(object sender, RoutedEventArgs e)
    {
      Value += Step;
    }

    private void cmdDown_Click(object sender, RoutedEventArgs e)
    {
      Value -= Step;
    }

    private void tb_main_Loaded(object sender, RoutedEventArgs e)
    {
      ValueChanged(this, new EventArgs());
    }

    private void Border_PreviewTextInput(object sender, TextCompositionEventArgs e)
    {

    }

    private void Border_LostFocus(object sender, RoutedEventArgs e)
    {

    }
  }
}
