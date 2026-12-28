using System.Collections.Generic;

using Fahrenheit;
using Fahrenheit.FFX;

using FfxCall = Fahrenheit.FFX.FhCall;

namespace FfxUe5;

// Bot: Reads what a node of the sphere grid can be (kernel panel), which FUN_00a54810 loads as FFX starts.
internal static unsafe class SphereNodeKindTable
{
    public const nint PointerRva = 0x16860E0;

    private const uint StatTargets = (uint)SphereTargets.ABILITY - 1;

    public static List<SphereNodeKindRow> Read()
    {
        List<SphereNodeKindRow> rows = [];
        nint table = FhUtil.get_at<nint>(PointerRva);
        foreach (ExcelHeader header in ExcelHeaders.Of((byte*)table))
            for (int id = header.index_first; id <= header.index_last; id++)
            {
                int text;
                var kind = (SphereGridNodeType*)FfxCall.MsGetExcelData.fnptr!(id, table, &text);
                rows.Add(new SphereNodeKindRow(
                    id,
                    FfxMenuText.Label((byte*)text + kind->name.standard.text_offset),
                    FfxMenuText.Lines((byte*)text + kind->help.standard.text_offset),
                    kind->amount,
                    FfxTerms.Flagged<FfxStat>((uint)kind->sphere_effect & StatTargets),
                    kind->sphere_effect.HasFlag(SphereTargets.ABILITY) ? (int)kind->ability_id : 0));
            }
        return rows;
    }
}
