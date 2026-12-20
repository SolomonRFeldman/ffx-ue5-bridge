using System.Collections.Generic;
using System.Linq;

namespace FfxUe5;

// Bot: Where a clip lies in its motion, in frames: those of the clips before it, and the whole motion's. Default for a clip the
// motion's script never plays.
internal readonly record struct MotionPlace(int Offset, int MotionFrames)
{
    public bool IsInMotion => MotionFrames > 0;
}

// Bot: Lays a motion's clips end to end, whole, in the order its script first plays them, following Jump to the motion's own
// label. The interpreter (0x837900) runs the script in a straight line otherwise, so a clip's place never depends on play.
internal static unsafe class MotionTimeline
{
    public static MotionPlace PlaceOf(nint mseq, MotionSequence sequence, int clipIndex)
    {
        List<short> clips = ClipsOf(sequence);
        int position = clips.IndexOf((short)clipIndex);
        if (position < 0) return default;

        int FramesOf(short clip) => MotionBankReader.ReadClipFrames(mseq, clip);
        return new MotionPlace(clips.Take(position).Sum(FramesOf), clips.Sum(FramesOf));
    }

    private static List<short> ClipsOf(MotionSequence sequence)
    {
        List<short>   clips  = new();
        HashSet<nint> walked = new();

        for (nint script = sequence.Script; walked.Add(script); )
        {
            List<MotionSequenceOp> ops = MotionSequenceScript.Decode(script);
            foreach (MotionSequenceOp op in ops)
            {
                if (op.Code == MotionSequenceOpCode.Play && !clips.Contains(op.Operands[0])) clips.Add(op.Operands[0]);
            }

            if (ops.Count == 0 || ops[^1].Code != MotionSequenceOpCode.Jump) break;
            script = sequence.Script + *(short*)(sequence.Labels + ops[^1].Operands[0] * sizeof(short));
        }

        return clips;
    }
}
