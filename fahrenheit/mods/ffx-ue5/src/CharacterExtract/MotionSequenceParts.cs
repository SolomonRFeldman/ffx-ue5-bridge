using System.Collections.Generic;

namespace FfxUe5;

// Bot: Numbers a motion's clips from 1 in the order its script first plays them, following Jump to the motion's own label.
// The interpreter (0x837900) runs the script in a straight line otherwise, so the numbers never depend on play.
internal static unsafe class MotionSequenceParts
{
    // Bot: The part of a clip the motion's script never plays.
    public const int None = 0;

    public static int PartOf(MotionSequence sequence, int clipIndex)
    {
        List<short>   clips  = new();
        HashSet<nint> walked = new();

        for (nint script = sequence.Script; walked.Add(script); )
        {
            List<MotionSequenceOp> ops = MotionSequenceScript.Decode(script);
            foreach (MotionSequenceOp op in ops)
            {
                if (op.Code != MotionSequenceOpCode.Play || clips.Contains(op.Operands[0])) continue;

                clips.Add(op.Operands[0]);
                if (op.Operands[0] == clipIndex) return clips.Count;
            }

            if (ops.Count == 0 || ops[^1].Code != MotionSequenceOpCode.Jump) break;
            script = sequence.Script + *(short*)(sequence.Labels + ops[^1].Operands[0] * sizeof(short));
        }

        return None;
    }
}
