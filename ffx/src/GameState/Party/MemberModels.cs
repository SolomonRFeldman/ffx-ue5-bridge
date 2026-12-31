using Fahrenheit.FFX.Ids;

namespace FfxUe5;

// Bot: The models of the party, Seymour and the aeons: whatever they wear, close up, and each piece of an aeon that has several.
// c901 to c922 are further copies of the close-ups c101 to c122.
internal static class MemberModels
{
    public static readonly ModelsRecord All = new(
    [
        new(PlySaveId.PC_TIDUS,   [PcModelId.chr_tidu, PcModelId.chr_tidu_h, PcModelId.c901]),
        new(PlySaveId.PC_YUNA,    [PcModelId.chr_yuna, PcModelId.chr_yuna_h, PcModelId.chr_yuna_b, PcModelId.chr_yuna_hb, PcModelId.c902, PcModelId.c921]),
        new(PlySaveId.PC_AURON,   [PcModelId.chr_auro, PcModelId.chr_auro_h, PcModelId.chr_auro_y, PcModelId.c903]),
        new(PlySaveId.PC_KIMAHRI, [PcModelId.chr_kima, PcModelId.chr_kima_h, PcModelId.c904]),
        new(PlySaveId.PC_WAKKA,   [PcModelId.chr_wakk, PcModelId.chr_wakk_h, PcModelId.chr_wakk_d, PcModelId.c905]),
        new(PlySaveId.PC_LULU,    [PcModelId.chr_lulu, PcModelId.chr_lulu_h, PcModelId.c906]),
        new(PlySaveId.PC_RIKKU,   [PcModelId.chr_rikk, PcModelId.chr_rikk_h, PcModelId.chr_rikk_a, PcModelId.chr_rikk_la, PcModelId.c907]),
        new(PlySaveId.PC_SEYMOUR, [PcModelId.chr_seym, PcModelId.chr_seym_h, PcModelId.chr_seym_b, PcModelId.chr_seym_hb, PcModelId.c908, PcModelId.c922]),

        new(PlySaveId.PC_VALEFOR, [SummonId.chr_valfor]),
        new(PlySaveId.PC_IFRIT,   [SummonId.chr_rakusa]),
        new(PlySaveId.PC_IXION,   [SummonId.chr_martarm]),
        new(PlySaveId.PC_SHIVA,   [SummonId.chr_siva, SummonId.chr_siva2, SummonId.chr_siva3, SummonId.chr_siva4]),
        new(PlySaveId.PC_BAHAMUT, [SummonId.chr_bahamut]),
        new(PlySaveId.PC_ANIMA,   [SummonId.chr_anima, SummonId.chr_anima2, SummonId.chr_anima3, SummonId.chr_anima4, SummonId.chr_anima5]),
        new(PlySaveId.PC_YOJIMBO, [SummonId.chr_youjin, SummonId.chr_youjin2, SummonId.chr_youjin3, SummonId.chr_youjin4, SummonId.chr_youjin5, SummonId.chr_youjin6]),
        new(PlySaveId.PC_MAGUS1,  [SummonId.chr_megas1, SummonId.chr_megas4]),
        new(PlySaveId.PC_MAGUS2,  [SummonId.chr_megas2, SummonId.chr_megas5]),
        new(PlySaveId.PC_MAGUS3,  [SummonId.chr_megas3, SummonId.chr_megas6]),
    ]);
}
