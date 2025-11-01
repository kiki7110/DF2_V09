using System;
using System.Collections.Generic;
using System.Linq;
using System.Text;
using System.Threading.Tasks;
using System.IO;
using System.Configuration;
using FrondScope;
using System.Runtime.Serialization.Formatters.Binary;
using System.Runtime.Serialization;
//using DocumentFormat.OpenXml.Spreadsheet;
using System.Runtime.InteropServices;
using System.Collections.Concurrent;

namespace FrondScope
{
  public class DataReader
  {
    public static T? ReadStruct<T>(string path)
    {
      using (FileStream s = File.OpenRead(path))
      {
        using (BinaryReader reader = new BinaryReader(s))
        {
          byte[] bytes = reader.ReadBytes(Marshal.SizeOf(typeof(T)));

          if (bytes.Length == System.Runtime.InteropServices.Marshal.SizeOf(typeof(T)))
          {
            GCHandle handle = GCHandle.Alloc(bytes, GCHandleType.Pinned);
            T theStructure = (T)Marshal.PtrToStructure(handle.AddrOfPinnedObject(), typeof(T));
            handle.Free();
            return theStructure;
          }
          return default(T);
        }
      }
    }
    public static T[]? ReadArray<T>(string path, int skip = 0)
    {
      byte[] source = null;
      try
      {
        source = File.ReadAllBytes(path);
      }
      catch (Exception)
      {
        return null;
      }
      source = source.Skip(skip).ToArray();

      T[] destination = new T[source.Length / Marshal.SizeOf(typeof(T))];
      GCHandle handle = GCHandle.Alloc(destination, GCHandleType.Pinned);
      try
      {
        IntPtr pointer = handle.AddrOfPinnedObject();
        Marshal.Copy(source, 0, pointer, source.Length);
        return destination;
      }
      finally
      {
        if (handle.IsAllocated)
          handle.Free();
      }
    }
  }

  //using Settings = FrondScope.Properties.Settings;
  //public class LastQ<T> : BlockingCollection<T>
  //{
  //  public T Last { get; private set; }

  //  public new void Enqueue(T item)
  //  {
  //    Last = item;
  //    base.Add(item);
  //  }
  //}

}