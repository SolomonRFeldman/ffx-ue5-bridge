#include "Channels/FFXChannelText.h"

#include "Channels/FFXChannelSectionReader.h"
#include "Channels/FFXMirrorStoreReader.h"
#include "Channels/Format/FFXValueBytes.h"
#include "Channels/Format/FFXValueShape.h"
#include "Channels/Format/FFXValueText.h"

namespace
{
    FString DescribeStore(uint32 Session, const FString& Name, const FFFXValueShape& Shape)
    {
        FString Text = TEXT("a store");
        FFFXMirrorStoreReader Store(FFXChannelLayout::StoreName(Session, Name));
        Store.Refresh();
        for (const FString& Key : Store.GetKeys())
        {
            TArray<uint8> Bytes;
            if (!Store.Copy(Key, Bytes)) continue;
            FFFXValueReader Reader(Bytes);
            Text += FString::Printf(TEXT("\n  [%s]"), *Key) + FFXValueText::Describe(Shape, Reader, 2);
        }
        return Text;
    }

    FString DescribeEvents(const FFFXSentValue& Sent, const FFFXValueShape& Shape)
    {
        FFFXValueReader Reader(Sent.Bytes);
        const int32 Count = Reader.Count();
        FString Text = FString::Printf(TEXT("%d events in send %u"), Count, Sent.Send);
        for (int32 Index = 0; Index < Count; ++Index) Text += FString::Printf(TEXT("\n  [%d]"), Index) + FFXValueText::Describe(Shape, Reader, 2);
        return Text;
    }
}

FString FFXChannelText::Describe(uint32 Session, const FString& Name)
{
    FFFXChannelSectionReader Section(Session, Name);
    if (Session == 0 || !Section.Refresh()) return FString();

    FFFXValueReader ShapeReader(Section.GetShape());
    const TSharedPtr<const FFFXValueShape> Shape = FFFXValueShape::Read(ShapeReader);
    if (!Shape) return TEXT("its field names and types can't be read");
    if (Section.GetKind() == EFFXChannelKind::Store) return DescribeStore(Session, Name, *Shape);

    FFFXSentValue Sent;
    if (!Section.TryRead(Sent) || !Sent.bHasValue) return TEXT("nothing sent");
    if (Section.GetKind() == EFFXChannelKind::Event) return DescribeEvents(Sent, *Shape);

    FFFXValueReader Reader(Sent.Bytes);
    return TEXT("state") + FFXValueText::Describe(*Shape, Reader, 1);
}
