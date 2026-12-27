#include "Tests/FFXChannelFormatTest.h"

#include "Misc/AutomationTest.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXChannelFormatTest)

#if WITH_DEV_AUTOMATION_TESTS

#include "Channels/Format/FFXValueBytes.h"
#include "Channels/Format/FFXValueDecoder.h"
#include "Channels/Format/FFXValueEncoder.h"

namespace
{
    // Bot: A value and its shape as they cross.
    struct FSent
    {
        TSharedPtr<const FFFXValueShape> Shape;
        TArray<uint8> Bytes;
    };

    template <typename T>
    FSent Send(const T& Value)
    {
        FString Error;
        FFFXValueWriter ShapeWriter;
        FFFXValueShape::Of(*T::StaticStruct(), Error)->Write(ShapeWriter);
        FFFXValueReader ShapeReader(ShapeWriter.Bytes);

        FFFXValueWriter Writer;
        FFXValueEncoder::Encode(*T::StaticStruct(), &Value, Writer);
        return { FFFXValueShape::Read(ShapeReader), Writer.Bytes };
    }

    FFFXFormatTestMatch MakeMatch()
    {
        FFFXFormatTestMatch Match;
        Match.HomeScore = 3;
        Match.Half = 2;
        Match.Clock = 1.5f;
        Match.bOvertime = true;
        Match.AwayScore = -4;
        Match.Players.Add({ TEXT("Tidus \u30C6\u30A3"), FVector(1.0, 2.0, 3.0), { 7, 8, 9 } });
        Match.Players.Add({ TEXT(""), FVector(-1.0, 0.0, 0.5), {} });
        return Match;
    }
}

// Bot: A struct reads what another sent by field name, and says what it can't read.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFFXChannelFormatTest, "FFXBridge.Channels.Format",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFFXChannelFormatTest::RunTest(const FString& Parameters)
{
    const FFFXFormatTestMatch Match = MakeMatch();
    const FSent Sent = Send(Match);
    if (!TestTrue(TEXT("the shape crosses"), Sent.Shape.IsValid())) return false;

    FString Error;
    const TSharedPtr<const FFFXValueDecoder> Whole = FFFXValueDecoder::Make(*Sent.Shape, *FFFXFormatTestMatch::StaticStruct(), Error);
    if (!TestTrue(TEXT("the same struct matches"), Whole.IsValid())) return false;

    FFFXFormatTestMatch Read;
    Read.Players.SetNum(5);
    FFFXValueReader Reader(Sent.Bytes);
    TestTrue(TEXT("the value is whole"), Whole->Decode(Reader, &Read));
    TestTrue(TEXT("every field crosses"), FFFXFormatTestMatch::StaticStruct()->CompareScriptStruct(&Read, &Match, PPF_None));

    const TSharedPtr<const FFFXValueDecoder> Fewer = FFFXValueDecoder::Make(*Sent.Shape, *FFFXFormatTestSummary::StaticStruct(), Error);
    if (!TestTrue(TEXT("a struct may ask for fewer fields"), Fewer.IsValid())) return false;
    FFFXFormatTestSummary Summary;
    FFFXValueReader SummaryReader(Sent.Bytes);
    TestTrue(TEXT("the fewer fields are whole"), Fewer->Decode(SummaryReader, &Summary));
    TestEqual(TEXT("AwayScore, sent last"), Summary.AwayScore, static_cast<int64>(-4));
    TestEqual(TEXT("Clock"), Summary.Clock, 1.5);
    TestTrue(TEXT("bOvertime"), Summary.bOvertime);
    TestEqual(TEXT("Half"), Summary.Half, 2);

    TestFalse(TEXT("a number isn't text"), FFFXValueDecoder::Make(*Sent.Shape, *FFFXFormatTestWrongType::StaticStruct(), Error).IsValid());
    TestTrue(TEXT("the error names the field"), Error.Contains(TEXT("HomeScore")));
    TestFalse(TEXT("a field that isn't sent"), FFFXValueDecoder::Make(*Sent.Shape, *FFFXFormatTestNotSent::StaticStruct(), Error).IsValid());
    TestTrue(TEXT("the error names the missing field"), Error.Contains(TEXT("Penalties")));

    const FSent SentEnum = Send(FFFXFormatTestSentEnum{ 1, { 0, 1 } });
    const TSharedPtr<const FFFXValueDecoder> Enum = FFFXValueDecoder::Make(*SentEnum.Shape, *FFFXFormatTestEnum::StaticStruct(), Error);
    if (!TestTrue(TEXT("a wider number fills an enum"), Enum.IsValid())) return false;
    FFFXFormatTestEnum Side;
    FFFXValueReader EnumReader(SentEnum.Bytes);
    TestTrue(TEXT("the enum is whole"), Enum->Decode(EnumReader, &Side));
    TestTrue(TEXT("Side"), Side.Side == EFFXFormatTestSide::Away);
    TestTrue(TEXT("Kicks"), Side.Kicks.Num() == 2 && Side.Kicks[1] == EFFXFormatTestSide::Away);
    for (const int32 TooFar : { -1, 256 })
    {
        const FSent Far = Send(FFFXFormatTestSentEnum{ TooFar, {} });
        FFFXValueReader FarReader(Far.Bytes);
        TestFalse(TEXT("a number past the enum's size is refused"), Enum->Decode(FarReader, &Side));
        TestTrue(TEXT("the error names the enum"), FarReader.GetProblem().Contains(TEXT("Side")));
    }

    for (int32 Length = 0; Length < Sent.Bytes.Num(); ++Length)
    {
        FFFXFormatTestMatch Partial;
        FFFXValueReader Cut(MakeArrayView(Sent.Bytes.GetData(), Length));
        if (!TestFalse(TEXT("a cut value is refused"), Whole->Decode(Cut, &Partial))) return false;
    }
    return true;
}

#endif
