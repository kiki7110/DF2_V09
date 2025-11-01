using System;
using System.IO;
using System.Collections.Generic;
using System.Runtime.InteropServices;

using FrondScope;

namespace FrondScope
{

  public static class ScriptReader
  {
    public static List<TestParam> readScript(string path)
    {
      _li.Clear();

      foreach (string line in File.ReadLines(path))
      {
        parseLine(line.Trim());
      }

      return _li;
    }

    private static void parseLine(string line)
    {
      TestParam par = new TestParam();
      string[] subs = line.Split(' ');

      UInt32.TryParse(subs[0], out par.time);
      par.time *= 10;

      UInt16.TryParse(subs[1], out par.current1);
      Byte.TryParse(subs[2], out par.offset1);
      UInt16.TryParse(subs[3], out par.gain1);

      UInt16.TryParse(subs[4], out par.current2);
      Byte.TryParse(subs[5], out par.offset2);
      UInt16.TryParse(subs[6], out par.gain2);

      _li.Add(par);
    }

    private static List<TestParam> _li = new List<TestParam>();
  }
}

