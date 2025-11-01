using System;
using System.Collections.Generic;
using System.Configuration;
using System.Data;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;
using System.Windows;


namespace FrondScope
{

  /// <summary>
  /// Interaction logic for App.xaml
  /// </summary>
  public partial class App : Application
  {
    private static Mutex? _mutex = null;
    protected override void OnStartup(StartupEventArgs e)
    {
      const string appName = "FrondScope";
      bool createdNew;

      _mutex = new Mutex(true, appName, out createdNew);

      if (!createdNew)
      {
        var current = System.Diagnostics.Process.GetCurrentProcess();
        System.Diagnostics.Process.GetProcessesByName(current.ProcessName)
            .Where(t => t.Id != current.Id)
            .ToList()
            .ForEach(t => t.Kill()); 
      }

      base.OnStartup(e);
    }
  }
}
