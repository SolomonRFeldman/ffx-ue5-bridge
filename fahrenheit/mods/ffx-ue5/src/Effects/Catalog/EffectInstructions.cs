using System.Collections.Generic;
using System.IO;
using System.Numerics;

namespace FfxUe5;

// Bot: What one instruction of FFX's battle effect programs leads to, besides the instructions after it.
internal enum EffectInstructionEffect
{
    None,
    // Bot: Op 0x5D with mode 0 (FUN_0080af70): one child unit per target of the effect's owner, each anchored on
    // its target.
    CopyPerTarget,
}

// Bot: Where each instruction of FFX's battle effect programs ("ET", handlers at 0xC48EC8) continues, read from
// its handler: a handler returns the next instruction, so its length and branches are in its code. Words are u16:
// opcode in the low byte, 0x100 the overlay table (magic files only), the rest modes and flags. Offsets are in
// bytes from the instruction; branch and thread targets are pc + s16 at an operand. A mode a handler doesn't
// handle returns its own pc without yielding, which would hang FFX, so it is read as broken data.
internal static unsafe class EffectInstructions
{
    private const int OverlayBit = 0x100;

    // Bot: Opcodes without a handler: the dispatcher stops the thread there for the frame, every frame.
    private static readonly HashSet<int> Unhandled =
    [
        0x06, 0x07, 0x08, 0x10, 0x11, 0x18, 0x19, 0x1B, 0x1C, 0x20, 0x2C, 0x2D, 0x30, 0x31, 0x34, 0x3B, 0x42, 0x43,
        0x45, 0x46, 0x47, 0x49, 0x4B, 0x4C, 0x50, 0x58, 0x59, 0x5B, 0x5E, 0x60, 0x62, 0x65, 0x66, 0x69, 0x6A, 0x74,
        0x75, 0x76, 0x77, 0x78, 0x79, 0x7A, 0x7B, 0x7C, 0x87, 0x8B, 0x8D, 0x91, 0x93, 0x94, 0x95, 0x9A, 0x9B, 0x9D,
        0x9E, 0x9F, 0xA0, 0xA3, 0xA5, 0xA6, 0xA7, 0xAE, 0xB1, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6, 0xB7, 0xB8, 0xB9, 0xBA,
        0xBB, 0xBC, 0xBD, 0xBE, 0xBF, 0xC1, 0xC2, 0xC3, 0xC4, 0xC5, 0xC6, 0xC7, 0xC8, 0xCB, 0xCC, 0xCD, 0xCE, 0xCF,
        0xD0, 0xD1, 0xE2, 0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xEB, 0xEC, 0xED, 0xEE, 0xEF, 0xF0, 0xF1,
        0xF3, 0xF4, 0xF5, 0xF6, 0xF7, 0xF8, 0xF9, 0xFA, 0xFB, 0xFC, 0xFD,
    ];

    // Bot: Op 0xD4 jumps on the ground id under the anchor (FUN_0083d7e0, 0-9) through a table of self-relative s16.
    private const int GroundIds = 10;

    // Bot: Adds the instructions control can reach next to `next`.
    public static EffectInstructionEffect Step(byte* data, int length, int pc, List<int> next)
    {
        int w  = U16(data, length, pc);
        int op = w & 0xFF;
        int m  = (w >> 12) & 0xF;
        int m7 = (w >> 12) & 7;
        var at = new Successors(data, length, pc, next);

        if ((w & OverlayBit) != 0) throw Broken(pc, w, "uses the overlay table, which only magic files have");
        if (Unhandled.Contains(op)) return EffectInstructionEffect.None;

        switch (op)
        {
            case 0x00: case 0x01: case 0x1D: case 0xE1: return EffectInstructionEffect.None;
            case 0x02: at.Jump(2); break;
            case 0x03: at.Jump(2); at.Next(4); break;
            case 0x04: break;
            case 0x05: case 0x2F: Flags(at, pc, w, m7, 4, 4); break;
            case 0x2E: Flags(at, pc, w, m7, 6, 6); break;
            case 0x3E: if (m7 > 5) throw Broken(pc, w); Flags(at, pc, w, m7, 6, 6); break;
            case 0x09: at.Next(2); break;
            case >= 0x0A and <= 0x0F: case >= 0x12 and <= 0x17: case >= 0xD6 and <= 0xDB: case 0xE0:
                at.Next(2 + 2 * BitOperations.PopCount((uint)(w & 0xF000))); break;
            case 0x1A: at.Next(Mode(pc, w, m, (0, 2), (1, 2), (2, 2), (4, 2), (5, 2), (6, 2), (7, 2))); break;
            case 0x1E:
                switch (w & 0xE00)
                {
                    case 0x000: case 0x600: at.Next(4); break;
                    case 0x200: at.Next(4); at.Jump(2); break;
                    case 0x400: case 0x800: at.Next(6); break;
                    default: throw Broken(pc, w);
                }
                break;
            case 0x1F: case 0x8E when m <= 1: case 0xDD: at.Next(4); at.Jump(2); break;
            case 0x21: at.Next(Mode(pc, w, m, (0, 2), (1, 8))); break;
            case 0x22: at.Next(Mode(pc, w, m, (0, 2), (1, 2), (2, 2))); break;
            case 0x23: case 0x24: case 0x25: case 0x33: case 0x3C: case 0x4D: case 0x51: case 0x53: case 0x68:
            case 0x73: case 0x7D: case 0x7E: case 0x81: case 0xD2: at.Next(4); break;
            case 0x26: at.Next(4); at.Jump(2); break;
            case 0x27: at.Next(Mode(pc, w, m, (0, 4), (1, 4), (2, 4), (3, 2), (4, 6), (5, 4), (6, 2))); break;
            case 0x28: at.Next(Mode(pc, w, m, (0, 4), (1, 2), (2, 2), (3, 2), (4, 6), (5, 2), (6, 4))); break;
            case 0x29: at.Next(Mode(pc, w, m, (0, 4), (1, 2), (2, 2), (4, 6), (5, 2))); break;
            case 0x2A: case 0x37: case 0x4F: case 0x56: case 0x57: case 0x5F: case 0xDE: at.Next(2); break;
            case 0x2B: at.Next(Mode(pc, w, m, (0, 4), (1, 2), (2, 2), (3, 2), (4, 6), (5, 6), (6, 6), (7, 2), (8, 2), (9, 2), (0xA, 2), (0xB, 6), (0xC, 4))); break;
            case 0x32: at.Next(4); at.Jump(2); break;
            case 0x35: at.Next(Mode(pc, w, m, (0, 2))); break;
            case 0x36: at.Next(Mode(pc, w, m, (0, 8), (1, 8))); break;
            case 0x38: at.Next(Mode(pc, w, m, (0, 2), (3, 2), (4, 2), (6, 2), (1, 6), (2, 6), (5, 6))); break;
            case 0x39: at.Next(m == 6 ? 6 : 4); break;
            case 0x3A: at.Next(6 + 2 * S16(data, length, pc + 2)); break;
            case 0x3D:
                switch (S16(data, length, pc + 2))
                {
                    case 1: at.Next(6); at.Jump(4); break;
                    case 2: at.Next(4); break;
                    case 3: case 4: at.Next(6); break;
                    default: throw Broken(pc, w);
                }
                break;
            case 0x3F: at.Next(Mode(pc, w, m, (0, 6), (1, 4), (2, 2), (3, 6), (4, 6), (5, 2))); break;
            case 0x40: at.Next(Mode(pc, w, m, (0, 4), (1, 4), (4, 4), (5, 4), (2, 10), (3, 2))); break;
            case 0x41: at.Next(Mode(pc, w, m, (0, 4), (1, 2), (2, 4))); break;
            case 0x44:
                at.Next(m == 2 ? 6 + ((2 * S16(data, length, pc + 4)) & 0xFFFF) : Mode(pc, w, m, (0, 8), (1, 4), (3, 4), (4, 2)));
                break;
            case 0x48: at.Next(Mode(pc, w, m, (0, 2), (2, 2), (3, 2), (4, 2), (5, 2), (0xA, 2), (0xB, 2), (6, 6), (7, 6), (8, 4), (9, 4))); break;
            case 0x4A: at.Next(Mode(pc, w, m, (0, 6), (1, 10))); break;
            case 0x4E:
                if (m == 2) { at.Next(2); at.Next(6); }
                else at.Next(Mode(pc, w, m, (0, 8), (1, 4)));
                break;
            case 0x52:
                switch (S16(data, length, pc + 2))
                {
                    case 1: case 2: case 4: case >= 6 and <= 12: at.Next(4); break;
                    case 5: at.Next(6); break;
                    case 3: case >= 13 and <= 20: at.Next(6); at.Jump(4); break;
                    default: throw Broken(pc, w);
                }
                break;
            case 0x54: at.Next(Mode(pc, w, m, (0, 2), (1, 2))); break;
            case 0x55: at.Next(Mode(pc, w, m, (0, 6), (1, 4), (2, 2))); break;
            case 0x5A: at.Next(8); break;
            case 0x5C: at.Next(Mode(pc, w, m, (0, 4), (1, 4))); break;
            case 0x5D:
                switch (w & 0xC000)
                {
                    case 0x0000: at.Next(4); at.Jump(2); return EffectInstructionEffect.CopyPerTarget;
                    case 0x4000: at.Next(6); at.Jump(2); break;
                    default: throw Broken(pc, w);
                }
                break;
            case 0x61: case 0x67: case 0x92: at.Next(6); break;
            case 0x63: at.Next(Mode(pc, w, m, (0, 6))); break;
            case 0x64:
                switch (m)
                {
                    case 0: case 8: at.Next(2); break;
                    case 1: case 2: case 3: case 5: at.Next(4); break;
                    case 6: case 9: case 10: at.Next(4); at.Jump(2); break;
                    default: throw Broken(pc, w);
                }
                break;
            case 0x6B: at.Next(Mode(pc, w, m, (0, 2), (1, 6), (2, 4), (3, 4))); break;
            case 0x6C: at.Next(Mode(pc, w, m, (0, 6))); break;
            case 0x6D: at.Next(Mode(pc, w, m, (0, 4), (1, 4))); break;
            case 0x6E: if (m > 1) throw Broken(pc, w); at.Next(8); at.Jump(6); break;
            case 0x6F: at.Next(Mode(pc, w, m, (0, 6), (1, 4), (2, 6), (3, 8), (4, 6), (5, 4), (6, 8))); break;
            case 0x70:
                switch (m)
                {
                    case 0: case 1: case 2: case 3: case 8: case 9: at.Next(6); at.Jump(4); break;
                    case 4: case 5: case 6: case 0xA: case 0xB: at.Next(4); break;
                    default: throw Broken(pc, w);
                }
                break;
            case 0x71: at.Next(Mode(pc, w, m, (0, 4))); break;
            case 0x72: if (m > 6) throw Broken(pc, w); at.Next(m <= 3 ? 2 : 4); break;
            case 0x7F: if (m != 0) at.Next(4); break;
            case 0x80:
                switch (m)
                {
                    case 0: at.Next(6); at.Jump(4); break;
                    case 3: at.Next(8); at.Jump(6); break;
                    default: at.Next(Mode(pc, w, m, (1, 2), (2, 6), (4, 4), (5, 2))); break;
                }
                break;
            case 0x82: at.Next(Mode(pc, w, m, (0, 4), (1, 2), (2, 2))); break;
            case 0x83: if ((w & 0x0F00) != 0) throw Broken(pc, w); at.Next(6); at.Jump(2); break;
            case 0x84: at.Next(Mode(pc, w, S16(data, length, pc + 2), (0, 6), (1, 4), (2, 18), (4, 4), (8, 10), (9, 6), (10, 10), (11, 10), (12, 2), (13, 2))); break;
            case 0x85: at.Next(Mode(pc, w, m, (0, 8), (1, 2), (2, 18), (3, 2), (4, 2), (5, 2), (6, 2), (7, 2))); break;
            case 0x86: at.Next(Mode(pc, w, m, (0, 8), (1, 6), (2, 6), (3, 6))); break;
            case 0x88: at.Next(Mode(pc, w, m, (0, 6), (1, 6), (2, 8))); break;
            case 0x89: at.Next(Mode(pc, w, m, (0, 6), (1, 4), (2, 12), (4, 2), (5, 2), (6, 14))); break;
            case 0x8A: at.Next(Mode(pc, w, m, (0, 4), (1, 4), (5, 4), (2, 2), (3, 2), (4, 2), (6, 2), (7, 2), (8, 2))); break;
            case 0x8C:
                if (m == 8) { at.Next(6); at.Jump(4); }
                else at.Next(Mode(pc, w, m, (0, 2), (1, 6), (2, 2), (3, 16), (4, 2), (5, 4), (6, 2), (7, 2)));
                break;
            case 0x8E: throw Broken(pc, w);
            case 0x8F: at.Next(Mode(pc, w, (w >> 12) & 7, (0, 4), (1, 4), (2, 6))); break;
            case 0x90: if (m >= 0xC) throw Broken(pc, w); at.Next(2); break;
            case 0x96: at.Next(Mode(pc, w, m, (0, 2), (1, 2))); break;
            case 0x97: if (m >= 0xE) throw Broken(pc, w); at.Next(m == 8 ? 6 : 2); break;
            case 0x98: case 0x99: at.Next(Mode(pc, w, m, (0, 4), (1, 4), (2, 4), (3, 2), (4, 4), (5, 10), (6, 6), (7, 4), (8, 6), (9, 8), (10, 4))); break;
            case 0x9C:
            {
                int selector = (w & 0x400) != 0 ? 2 : 0;
                if (m == 0) at.Next(selector + 6);
                else if (m <= 5) at.Next(selector + 4);
                else if (selector != 0) at.Next(selector);
                else throw Broken(pc, w);
                break;
            }
            case 0xA1:
                switch (m)
                {
                    case 0: case 1: case 2: case 7: case 8: at.Next(6); at.Jump(4); break;
                    case 5: case 6: at.Next(8); at.Jump(6); break;
                    case 0xA: at.Next(2); break;
                    default: at.Next(4); at.Jump(2); break;
                }
                break;
            case 0xA2:
                if (m == 3) { at.Next(6); at.Jump(2); at.Jump(4); }
                else if (m <= 6) { at.Next(4); at.Jump(2); }
                else throw Broken(pc, w);
                break;
            case 0xA4:
                at.Next(((w & 0x400) != 0 ? 2 : 0) + ((w & 0x800) != 0 ? 6 : 8));
                if ((w & 0x200) == 0) at.Jump(2);
                break;
            case 0xA8: at.Next(Mode(pc, w, m, (0, 2), (1, 2), (3, 2), (4, 2), (2, 10))); break;
            case 0xA9: case 0xAD: at.Next(((w & 0x400) != 0 ? 2 : 0) + 6); break;
            case 0xAA: at.Next(Mode(pc, w, m, (0, 4), (1, 4))); break;
            case 0xAB: at.Next(Mode(pc, w, m, (0, 10), (1, 4), (2, 2), (3, 2), (4, 18), (5, 18), (6, 2), (7, 4))); break;
            case 0xAC: at.Next(Mode(pc, w, m, (0, 4), (1, 2), (2, 16))); break;
            case 0xAF: at.Next(Mode(pc, w, m, (0, 4), (1, 6), (2, 4), (3, 6), (4, 8))); break;
            case 0xB0: at.Next(Mode(pc, w, m, (0, 4), (1, 4), (2, 4), (3, 4), (8, 4), (9, 2))); break;
            case 0xC0: if (U16(data, length, pc + 2) is < 1 or > 8) throw Broken(pc, w); at.Next(4); break;
            case 0xC9: if (S16(data, length, pc + 2) is not (0 or 1)) throw Broken(pc, w); at.Next(4); break;
            case 0xCA: at.Next(Mode(pc, w, m, (0, 6), (1, 6))); break;
            case 0xD3: at.Next(Mode(pc, w, m, (0, 4), (1, 4), (2, 2), (3, 2))); break;
            case 0xD4:
            {
                if (m != 0) throw Broken(pc, w);
                int table = pc + S16(data, length, pc + 2);
                for (int ground = 0; ground < GroundIds; ground++) at.Add(table + 2 * ground + S16(data, length, table + 2 * ground));
                break;
            }
            case 0xD5: at.Next(6); if (m == 1) at.Jump(4); break;
            case 0xDC: at.Next(Mode(pc, w, m, (0, 8), (1, 2), (2, 8))); break;
            case 0xDF: if (S16(data, length, pc + 2) != 0) throw Broken(pc, w); at.Next(10); break;
            case 0xF2: at.Next(Mode(pc, w, m, (0, 4), (1, 4))); break;
            case 0xFE: at.Next(Mode(pc, w, U16(data, length, pc + 2), (0, 6), (1, 6), (2, 8), (3, 8), (4, 6), (5, 8))); break;
            case 0xFF: at.Next((w & 0x400) != 0 ? 8 : 2); break;
            default: throw Broken(pc, w, "has no rule");
        }
        return EffectInstructionEffect.None;
    }

    // Bot: Ops 0x05, 0x2E, 0x2F and 0x3E: mode (w >> 12) & 7 sets, clears, branches on or waits on flag bits.
    private static void Flags(Successors at, int pc, int w, int mode, int length, int branchOperand)
    {
        switch (mode)
        {
            case 0: case 1: case 4: case 5: case 6: at.Next(length); break;
            case 2: case 3: at.Next(length + 2); at.Jump(branchOperand); break;
            default: throw Broken(pc, w);
        }
    }

    private static int Mode(int pc, int w, int mode, params (int Mode, int Length)[] lengths)
    {
        foreach ((int each, int length) in lengths)
            if (each == mode) return length;
        throw Broken(pc, w);
    }

    private static InvalidDataException Broken(int pc, int w, string why = "has a mode its handler doesn't handle") =>
        new($"effect instruction 0x{w:X4} at 0x{pc:X} {why}");

    private static int U16(byte* data, int length, int offset)
    {
        if (offset < 0 || offset + sizeof(ushort) > length) throw new InvalidDataException($"effect program reads 0x{offset:X}, outside its effect data (0x{length:X} bytes)");
        return *(ushort*)(data + offset);
    }

    private static int S16(byte* data, int length, int offset) => (short)U16(data, length, offset);

    private readonly struct Successors
    {
        private readonly byte*     _data;
        private readonly int       _length;
        private readonly int       _pc;
        private readonly List<int> _next;

        public Successors(byte* data, int length, int pc, List<int> next)
        {
            _data = data;
            _length = length;
            _pc = pc;
            _next = next;
        }

        public void Next(int bytes) => _next.Add(_pc + bytes);
        public void Jump(int operand) => _next.Add(_pc + S16(_data, _length, _pc + operand));
        public void Add(int target) => _next.Add(target);
    }
}
