using System.Collections.Frozen;
using System.Collections.Generic;

namespace FfxUe5;

// Bot: How many leading u32 words of a slot's work block (slot +0xC) each behaviour reads, from a static sweep of
// every behaviour function in the 0xC3A508 table (and the callees the slot or work pointer is passed to) for reads
// through slot+0xC. The words are offsets into the instance's work memory that wire behaviours together (e.g.
// pppColAccele writes the colour velocity pppColMove reads). Words past these are never read and hold stale
// authoring-tool data; the last slot's block also runs into the node's editor table, which nothing reads either.
internal static class FpWorkBlockUsage
{
    private static readonly (int Words, string Names)[] WordsRead =
    [
        (1, """
            pppAngle pppAngleLoop pppColor pppDrawHook pppDrawMdl pppDrawMdl2 pppDrawMdlBS pppDrawMdlSemi
            pppDrawMdlSemi2 pppEiWindFun pppEiZCrctDisPos pppKeBornRnd pppKeBornRnd2 pppKeBornRnd3 pppKeBornRnd4
            pppKeBornRnd5 pppKeBornRnd6 pppKeDrct pppKeLnsLp pppKeLnsLpT pppKeOfsPt pppKeThTp pppKeThTp2
            pppKeTkFade pppKeZCrct pppKeZCrctShp pppMatrixLoc pppNeiChrPointLight pppNeiDrawMdlPointLight
            pppNeiDrawMdlSemiPointLight pppNeiLightEikyo pppPObjPoint pppPoint pppPointLoop pppRandCV pppRandChar
            pppRandDownCV pppRandDownChar pppRandDownFV pppRandDownFloat pppRandDownHCV pppRandDownIV
            pppRandDownInt pppRandDownShort pppRandFV pppRandFloat pppRandHCV pppRandIV pppRandInt pppRandShort
            pppRandUpCV pppRandUpChar pppRandUpFV pppRandUpFloat pppRandUpHCV pppRandUpIV pppRandUpInt
            pppRandUpShort pppSRandCV pppSRandDownCV pppSRandDownFV pppSRandDownHCV pppSRandFV pppSRandHCV
            pppSRandUpCV pppSRandUpFV pppSRandUpHCV pppScale pppScaleLoop pppVertexAp pppVertexApAt
            pppVertexApDisPos pppVertexApLc pppVtMime
            """),
        (2, """
            pppAccele pppAngAccele pppAngMove pppAngMoveLoop pppColAccele pppColMove pppDrawFilter pppDrawRain
            pppDrawShape pppDrawSprite pppEiWfacc pppKeBornPtCmpl pppKeDMat pppKeDMatFr pppKeDMatPht
            pppKeDMatPhtFr pppKeGrvTgt pppKeHitBall pppKeLnsArnd pppKeLnsArndT pppKeLnsClm pppKeLnsClmT
            pppKeLnsCrn pppKeLnsCrnT pppKeLnsFls pppKeLnsFlsT pppKeLnsLpSft pppKeMatSN pppKeMdlBmp pppKeMvYpEff
            pppKeShpTail pppKeShpTail2 pppKeShpTail3 pppKeThHitBorn pppKeThSft pppMatrixScl pppMove pppMoveLoop
            pppNeiDrawShapePointLight pppPointAp pppPointRAp pppSclAccele pppSclMove pppSclMoveLoop
            pppVertexAttend
            """),
        (3, """
            pppDrawMdl3 pppDrawMdlCamera pppDrawMdlCameraLoop pppDrawMdlInf pppDrawMdlLoop pppDrawMdlPSim
            pppDrawMdlSea pppDrawMdlSemi3 pppDrawMdlTs pppDrawMdlTs2 pppDrawShapeCamera pppDrawShapeCameraDisPos
            pppDrawShapeField pppDrawShapeFieldGlobal pppDrawShapeFieldRev pppDrawShapeFieldSpd pppFpPointLight
            pppFpPointLightModel pppFpPointLightVsf pppKeGrvEff pppKeHitBorn pppKeHitChkPxB pppKeHmgEff
            pppKeMdlDtt pppKeMdlTfd pppKeMdlTfd2 pppKeMdlTfdUv pppKeMdlTfdUv2 pppKeOfsMatXYZ pppKeShpTailPht
            pppKeTh pppMatrix pppMatrixLoop pppMatrixXYZ pppMatrixXZY pppMatrixYXZ pppMatrixYZX pppMatrixZXY
            pppMatrixZYX pppNeiDrawMdlTsPointLight pppNeiPointLight
            """),
        (4, """
            pppDrawMdlLoopDisPos pppDrawMdlLoopZ pppDrawMdlTs3 pppDrawShapeX pppFpPointLightModelScl
            pppFpPointLightVsfScl pppKeMatPht pppKeMdlTfd3 pppKeMdlTfdUv3 pppKeShpDtt pppKeShpTail2X
            pppKeShpTail3X pppKeShpTailX
            """),
        (5, "pppDrawShapeRev"),
        (6, "pppDrawMdlRev"),
    ];

    private static readonly FrozenDictionary<string, int> WordsByBehaviour = Build();

    public static int WordsReadBy(string behaviour) => WordsByBehaviour.GetValueOrDefault(behaviour);

    private static FrozenDictionary<string, int> Build()
    {
        var words = new Dictionary<string, int>();
        foreach ((int count, string names) in WordsRead)
            foreach (string name in names.Split((char[]?)null, System.StringSplitOptions.RemoveEmptyEntries))
                words[name] = count;
        return words.ToFrozenDictionary();
    }
}
