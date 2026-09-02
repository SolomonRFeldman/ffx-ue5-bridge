using System;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

using Fahrenheit;
using Fahrenheit.FFX;

namespace FfxUe5;

// Bot: Hook on SG:Add MGRP, FUN_00836c90(mgrp, kind, group, owner), verified cdecl, recording each motion
// file's identity with the room current at registration. Observe only.
internal sealed class MotionBankRegistrationHook
{
    private const int AddMgrpRva = 0x436C90;

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void d_AddMgrp(nint mgrp, int kind, int group, int owner);

    private static FhCallHandle<d_AddMgrp> Handle
        => new(new FhCallLocation("FFX.exe", AddMgrpRva));

    private readonly FhLogger _logger;

    public MotionBankRegistrationHook(FhLogger logger) => _logger = logger;

    public bool Install(FhModule owner)
    {
        bool hooked = Handle.hook(owner, h_add_mgrp);
        if (!hooked) _logger.Error("[bank-registration] SG:Add MGRP hook failed");
        return hooked;
    }

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private unsafe void h_add_mgrp(nint mgrp, int kind, int group, int owner)
    {
        try
        {
            if (mgrp != 0)
                MotionBankIdentities.Record(mgrp, new((MotionBankKind)(short)kind, (short)group, owner, Globals.save_data->current_room_id));
        }
        catch (Exception ex)
        {
            _logger.Error($"[bank-registration] record threw: {ex.Message}");
        }

        Handle.chain_from(h_add_mgrp).fnptr!(mgrp, kind, group, owner);
    }
}
