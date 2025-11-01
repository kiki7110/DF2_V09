using DocumentFormat.OpenXml.Drawing;
using DocumentFormat.OpenXml.Spreadsheet;
using System;
using System.Collections.Generic;
using System.Linq;
using System.Runtime.ConstrainedExecution;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading.Tasks;
using static System.Windows.Forms.AxHost;

namespace FrondScope
{
  public enum cmd_e : byte
  {
    CMD_STATE = 0x51,  // bool
    CMD_RATE = 0x52,  // uint32 (kHz)
    CMD_SWAP = 0x53,  // bool
    CMD_LASER = 0x54,  // bool
    CMD_CURR = 0x55,  // u16, u8 (value, chn)
    CMD_GAIN = 0x56,  // u16, u8 (value, chn)
    CMD_OFFSET = 0x57,  // u8, u8 (value, chn)
    CMD_SCRIPT = 0x58,  // script_line
    CMD_MODE = 0x59,  // bool
    CMD_MUX = 0x5a,  // u8 (0-3)
    CMD_PGA = 0x5b,  // u8, 88 (value, chn)
    CMD_AUTO = 0x5c,  // cal_patam
    CMD_CANCEL = 0x5d,  // abort auto CAL
    CMD_SWITCH = 0x5e,  // data switch 0 = raw, 1 = clean, 2 = detection (reserved)
    CMD_CLEANPARAM = 0x5f,   // data switch 0 = raw, 1 = clean, 2 = detection (reserved)
    CMD_DETECTPARAM = 0x60
  }

  public class CmdBase
  {
    private const byte SYNC_PATTERN = 0xa5;

    protected const int offsetSync = 0;
    protected const int offsetCode = 1;
    protected const int offsetZero = 2;
    protected const int offsetLen = 3;
    protected const int offsetData = 4;

    protected byte[] ar;

    public CmdBase(cmd_e code)
    {
      ar = new byte[64];
      ar[offsetSync] = SYNC_PATTERN;
      ar[offsetCode] = (byte)code; ar[offsetLen] = 0;
    }
    public int PacketSize
    {
      get { return ar[offsetLen] + offsetData; }
      private set { }
    }
    public int DataSize
    {
      get { return ar[offsetLen]; }
      set { ar[offsetLen] = (byte)value; }
    }
    public byte[] GetBytes() { return ar.Take(PacketSize).ToArray(); }
    public void SetData(byte b, int position = 0)
    {
      ar[offsetData + position] = b;
      DataSize = 1;
    }
    public void SetData(bool b, int position = 0)
    {
      ar[offsetData + position] = (byte)(b ? 1 : 0);
      DataSize = 1;
    }
    public void SetData(UInt16 s, int position = 0)
    {
      Array.Copy(BitConverter.GetBytes(s), 0, ar, offsetData + position, 2);
      DataSize = 2;
    }
    public void SetData(UInt32 u, int position = 0)
    {
      Array.Copy(BitConverter.GetBytes(u), 0, ar, offsetData + position, 4);
      DataSize = 4;
    }
    public void SetData(float f, int position = 0)
    {
      Array.Copy(BitConverter.GetBytes(f), 0, ar, offsetData + position, 4);
      DataSize = 4;
    }

    public void SetData<T>(T structure, int position = 0) where T : struct
    {
      byte[] ba = TypeUtil<T>.StructureToByteArray(structure);
      Array.Copy(ba, 0, ar, offsetData + position, ba.Length);
      DataSize = ba.Length;
    }
  }
  public class StateCmd : CmdBase
  {
    public StateCmd(bool state) : base(cmd_e.CMD_STATE)
    {
      SetData(state);
    }
  }
  public class RateCmd : CmdBase
  {
    public RateCmd(uint hz) : base(cmd_e.CMD_RATE)
    {
      SetData<uint>(hz);
    }
  }
  public class SwapCmd : CmdBase
  {
    public SwapCmd(bool state) : base(cmd_e.CMD_SWAP)
    {
      SetData(state);
    }
  }
  public class LaserCmd : CmdBase
  {
    public LaserCmd(bool state) : base(cmd_e.CMD_LASER)
    {
      SetData(state);
    }
  }
  public class CurrentCmd : CmdBase
  {
    public CurrentCmd(UInt16 cur, channel_e chn) : base(cmd_e.CMD_CURR)
    {
      SetData(new ChnCurrent(chn, cur));
    }
  }
  public class GainCmd : CmdBase
  {
    public GainCmd(UInt16 gain, channel_e chn) : base(cmd_e.CMD_GAIN)
    {
      SetData(new ChnGain(chn, gain));
    }
  }
  public class OffsetCmd : CmdBase
  {
    public OffsetCmd(byte offset, channel_e chn) : base(cmd_e.CMD_OFFSET)
    {
      SetData(new ChnOffset(chn, offset));
    }
  }
  public class ScriptCmd : CmdBase
  {
    public ScriptCmd(TestParam param) : base(cmd_e.CMD_GAIN)
    {
      SetData<TestParam>(param);
    }
  }
  public class CalModeCmd : CmdBase
  {
    public CalModeCmd(bool state) : base(cmd_e.CMD_MODE)
    {
      SetData(state);
    }
  }
  public class MuxCmd : CmdBase
  {
    public MuxCmd(byte state) : base(cmd_e.CMD_MUX)
    {
      SetData(state);
    }
  }
  public class PgaCmd : CmdBase
  {
    public PgaCmd(byte gain, channel_e chn) : base(cmd_e.CMD_PGA)
    {
      SetData(gain);
      SetData((byte)chn, 1);
      DataSize = 2;
    }
  }

  public class AutoCalCmd : CmdBase
  {
    public AutoCalCmd(CalParam param) : base(cmd_e.CMD_AUTO)
    {
       SetData<CalParam>(param);
    }
  }
  public class CancelCalCmd : CmdBase
  {
    public CancelCalCmd() : base(cmd_e.CMD_CANCEL)
    {
    }
  }
  public class SwitchCmd : CmdBase
  {
    public SwitchCmd(byte val) : base(cmd_e.CMD_SWITCH)
    {
      SetData(val);
    }
  }
  public class CleanParamCmd : CmdBase
  {
    public CleanParamCmd(cleanParam_t param) : base(cmd_e.CMD_CLEANPARAM)
    {
      SetData<cleanParam_t>(param);
    }
  }
  public class DetectParamCmd : CmdBase
  {
    public DetectParamCmd(param_t param) : base(cmd_e.CMD_DETECTPARAM)
    {
      SetData<param_t>(param);
    }
  }

}
