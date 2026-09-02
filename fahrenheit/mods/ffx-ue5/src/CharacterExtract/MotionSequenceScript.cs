using System.Collections.Generic;

namespace FfxUe5;

internal enum MotionSequenceOpCode : byte
{
    End     = 0,
    Play    = 1,
    WaitEnd = 2,
    Wait    = 3,
    Jump    = 4,
    Stop    = 5,
    Until   = 6,
}

// Bot: Play's operands are clip, loop mode, from marker, to marker; Wait, Until and Jump carry one.
internal readonly record struct MotionSequenceOp(MotionSequenceOpCode Code, short[] Operands);

// Bot: Lists a motion sequence script's ops (its interpreter is at 0x837900) up to End, Stop, Jump or an unknown op.
internal static unsafe class MotionSequenceScript
{
    public static List<MotionSequenceOp> Decode(nint script)
    {
        List<MotionSequenceOp> ops = new();

        for (byte* cursor = (byte*)script; ; )
        {
            MotionSequenceOpCode code = (MotionSequenceOpCode)(*cursor);
            if (code > MotionSequenceOpCode.Until) break;

            short[] operands = new short[OperandCount(code)];
            for (int index = 0; index < operands.Length; ++index) operands[index] = *(short*)(cursor + 1 + index * sizeof(short));

            ops.Add(new MotionSequenceOp(code, operands));
            if (code is MotionSequenceOpCode.End or MotionSequenceOpCode.Stop or MotionSequenceOpCode.Jump) break;

            cursor += 1 + operands.Length * sizeof(short);
        }

        return ops;
    }

    private static int OperandCount(MotionSequenceOpCode code) => code switch
    {
        MotionSequenceOpCode.Play                                                            => 4,
        MotionSequenceOpCode.Wait or MotionSequenceOpCode.Until or MotionSequenceOpCode.Jump => 1,
        _                                                                                    => 0,
    };
}
