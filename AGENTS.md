# Guidance
Ideally only change the ffx-ue5 mod, but we forked the Fahrenheit source in case it makes more sense to change things there.

# Build & Deployment Commands

## Build Mod (ffx-ue5)
```powershell
.\fahrenheit\mods\ffx-ue5\build.ps1
# or clean first:
.\fahrenheit\mods\ffx-ue5\build.ps1 -Clean
```
Location: `fahrenheit/mods/ffx-ue5/build.ps1`

- Builds `ffx-ue5.csproj` (mod, x86 Release) → `ffx-ue5.dll`

## Build Fahrenheit Core (fahrenheit-src)
```powershell
.\fahrenheit-src\build.ps1
# or clean first:
.\fahrenheit-src\build.ps1 -Clean
```
Location: `fahrenheit-src/build.ps1`

- Builds `Fahrenheit.csproj` (core, Release) → `fh.dll`, `fhr.dll`
- Copies core binaries to `fahrenheit/bin/` (where the game loads from)

## Deploy UE5 Plugin
The UE5 plugin is applied by copying it to:
`<UE5 project>\Plugins`

Full replace of the file/folder there. No build required.

## Logs
```
fahrenheit\logs\<timestamp>\FfxUe5.UiStateLogModule.log
```

# Toolchain

## Disassembler (Capstone, Python)
**Capstone 5.0.9** (already `pip install`ed in
Python 3.14) to disassemble `FFX.exe` directly. FFX.exe is 10.6 MB; it's a
plain 32-bit PE so `rva + image_base` is straightforward to resolve.

Workflow:
```python
import capstone
with open(r'<game_dir>\FFX.exe', 'rb') as f:
    data = f.read()

# FFX.exe image base
IMAGE_BASE = 0x00400000
# .text section: VA 0x401000..0xXXX000, file offset = VA - 0x400000
def va_to_off(va): return va - 0x400000

md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
md.detail = True

# Scan the entire .text for `call <target_va>`
def find_callers(target_va):
    callers = []
    # Walk instructions, look for direct call (E8 rel32) where target == target_va
    for ins in md.disasm(data, IMAGE_BASE):
        if ins.mnemonic == 'call' and ins.operands and ins.operands[0].type == capstone.x86.X86_OP_IMM:
            if ins.operands[0].imm == target_va:
                callers.append(ins.address)
    return callers
```

`_disasm_helper.py` (raw byte reader at fixed offsets) is useful for reading known data structures, but for control flow use
Capstone. Prefer Fahrenheit over raw address poking where possible — use
`FhUtil.ptr_at<T>(address)` from C# rather than `Marshal.ReadIntPtr` from
Python.
