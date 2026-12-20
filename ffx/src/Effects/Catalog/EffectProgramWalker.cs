using System.Collections.Generic;

namespace FfxUe5;

// Bot: Finds every instruction an effect program can reach from its start, taking every branch and following the
// threads and child units it starts, and says whether any of them draws a copy per target.
internal static unsafe class EffectProgramWalker
{
    public static bool DrawsPerTarget(byte* data, int length, int start)
    {
        var seen = new HashSet<int>();
        var todo = new Stack<int>();
        var next = new List<int>();
        bool perTarget = false;
        todo.Push(start);
        while (todo.Count > 0)
        {
            int pc = todo.Pop();
            if (!seen.Add(pc)) continue;
            next.Clear();
            if (EffectInstructions.Step(data, length, pc, next) == EffectInstructionEffect.CopyPerTarget) perTarget = true;
            foreach (int each in next) todo.Push(each);
        }
        return perTarget;
    }
}
