using System.Collections.Generic;
using System.Text;

using Fahrenheit;

namespace FfxUe5;

// Bot: FFX's ppp behaviour name table (VA 0xC3A508, stride 0x28, a name pointer first); a program slot's first
// dword indexes it. It ends at the first entry whose pointer is outside the executable.
internal sealed unsafe class FpBehaviourNames
{
    private const nint TableRva   = 0x83A508;
    private const int  Stride     = 0x28;
    private const int  ImageSpan  = 0x1C00000;
    private const int  NameLength = 64;

    private readonly List<string> _names = new();

    public FpBehaviourNames()
    {
        byte* image = FhUtil.ptr_at<byte>(0);
        for (byte* entry = image + TableRva; ; entry += Stride)
        {
            byte* name = (byte*)*(uint*)entry;
            if (name <= image || name >= image + ImageSpan) break;
            int length = 0;
            while (length < NameLength && name[length] != 0) length++;
            _names.Add(Encoding.Latin1.GetString(name, length));
        }
    }

    public int Count => _names.Count;

    public string NameOf(uint index) => index < _names.Count ? _names[(int)index] : $"behaviour#{index}";
}
