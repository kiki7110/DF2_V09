
using System.IO;
using System.Reflection;
using System.Runtime.InteropServices;

using System;
namespace FrondScope
{
  public  static class CompiledTime
  {
    public static DateTime GetBuildDateTime(Assembly assembly)
    {
      return new DateTime(Builtin.CompileTime, DateTimeKind.Utc);
    }
  }
}
