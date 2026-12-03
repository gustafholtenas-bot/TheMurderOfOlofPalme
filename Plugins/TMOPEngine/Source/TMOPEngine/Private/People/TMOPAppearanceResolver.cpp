#include "People/TMOPAppearanceResolver.h"

#include "Engine/DataTable.h"

namespace
{
bool HasUsableGeometry(const FTMOPAppearanceAssetRow& Asset)
{
    return Asset.PartType == ETMOPAppearancePartType::Hair
        ? (!Asset.Mesh.IsNull() || !Asset.Groom.IsNull())
        : (!Asset.Mesh.IsNull() || !Asset.StaticMesh.IsNull());
}

void AddTagIfContains(const FString& Text, const TCHAR* Needle,
    const FName Tag, TSet<FName>& OutTags)
{
    if (Text.Contains(Needle, ESearchCase::IgnoreCase)) OutTags.Add(Tag);
}

void AddFreeTextTags(const FString& Source, TSet<FName>& OutTags)
{
    FString Text = Source.ToLower();
    Text.ReplaceInline(TEXT("-"), TEXT(" "));

    // Colours. Specific dark colours deliberately also receive the generic
    // Dark tag, giving them a stronger score than a merely blue/grey asset.
    AddTagIfContains(Text, TEXT("mörkblå"), TEXT("DarkBlue"), OutTags);
    AddTagIfContains(Text, TEXT("mörk blå"), TEXT("DarkBlue"), OutTags);
    AddTagIfContains(Text, TEXT("marinblå"), TEXT("DarkBlue"), OutTags);
    AddTagIfContains(Text, TEXT("navy"), TEXT("DarkBlue"), OutTags);
    AddTagIfContains(Text, TEXT("svart"), TEXT("Black"), OutTags);
    AddTagIfContains(Text, TEXT("black"), TEXT("Black"), OutTags);
    AddTagIfContains(Text, TEXT("mörkgrå"), TEXT("DarkGrey"), OutTags);
    AddTagIfContains(Text, TEXT("mörk grå"), TEXT("DarkGrey"), OutTags);
    AddTagIfContains(Text, TEXT("grå"), TEXT("Grey"), OutTags);
    AddTagIfContains(Text, TEXT("grey"), TEXT("Grey"), OutTags);
    AddTagIfContains(Text, TEXT("gray"), TEXT("Grey"), OutTags);
    AddTagIfContains(Text, TEXT("mörkbrun"), TEXT("DarkBrown"), OutTags);
    AddTagIfContains(Text, TEXT("mörk brun"), TEXT("DarkBrown"), OutTags);
    AddTagIfContains(Text, TEXT("brun"), TEXT("Brown"), OutTags);
    AddTagIfContains(Text, TEXT("brown"), TEXT("Brown"), OutTags);
    AddTagIfContains(Text, TEXT("beige"), TEXT("Beige"), OutTags);
    AddTagIfContains(Text, TEXT("oliv"), TEXT("Olive"), OutTags);
    AddTagIfContains(Text, TEXT("röd"), TEXT("Red"), OutTags);
    AddTagIfContains(Text, TEXT("red"), TEXT("Red"), OutTags);
    AddTagIfContains(Text, TEXT("vit"), TEXT("White"), OutTags);
    AddTagIfContains(Text, TEXT("white"), TEXT("White"), OutTags);
    AddTagIfContains(Text, TEXT("blå"), TEXT("Blue"), OutTags);
    AddTagIfContains(Text, TEXT("blue"), TEXT("Blue"), OutTags);
    if (Text.Contains(TEXT("mörk")) || Text.Contains(TEXT("dark")) ||
        OutTags.Contains(TEXT("Black")) || OutTags.Contains(TEXT("DarkBlue")) ||
        OutTags.Contains(TEXT("DarkGrey")) || OutTags.Contains(TEXT("DarkBrown")))
        OutTags.Add(TEXT("Dark"));

    // Garment types and common 1986 witness wording.
    AddTagIfContains(Text, TEXT("täckjack"), TEXT("Jacket"), OutTags);
    AddTagIfContains(Text, TEXT("täckjack"), TEXT("Quilted"), OutTags);
    AddTagIfContains(Text, TEXT("quilt"), TEXT("Quilted"), OutTags);
    AddTagIfContains(Text, TEXT("vadderad"), TEXT("Quilted"), OutTags);
    AddTagIfContains(Text, TEXT("dunjack"), TEXT("Quilted"), OutTags);
    AddTagIfContains(Text, TEXT("jack"), TEXT("Jacket"), OutTags);
    AddTagIfContains(Text, TEXT("jacket"), TEXT("Jacket"), OutTags);
    AddTagIfContains(Text, TEXT("skinnjack"), TEXT("LeatherJacket"), OutTags);
    AddTagIfContains(Text, TEXT("läderjack"), TEXT("LeatherJacket"), OutTags);
    AddTagIfContains(Text, TEXT("rock"), TEXT("Coat"), OutTags);
    AddTagIfContains(Text, TEXT("kappa"), TEXT("Coat"), OutTags);
    AddTagIfContains(Text, TEXT("coat"), TEXT("Coat"), OutTags);
    AddTagIfContains(Text, TEXT("parkas"), TEXT("Parka"), OutTags);
    AddTagIfContains(Text, TEXT("parka"), TEXT("Parka"), OutTags);
    AddTagIfContains(Text, TEXT("seglarjack"), TEXT("SailingJacket"), OutTags);
    AddTagIfContains(Text, TEXT("tröja"), TEXT("Sweater"), OutTags);
    AddTagIfContains(Text, TEXT("pullover"), TEXT("Sweater"), OutTags);
    AddTagIfContains(Text, TEXT("skjorta"), TEXT("Shirt"), OutTags);
    AddTagIfContains(Text, TEXT("byxor"), TEXT("Trousers"), OutTags);
    AddTagIfContains(Text, TEXT("byxa"), TEXT("Trousers"), OutTags);
    AddTagIfContains(Text, TEXT("jeans"), TEXT("Jeans"), OutTags);
    AddTagIfContains(Text, TEXT("kostymbyx"), TEXT("DressTrousers"), OutTags);
    AddTagIfContains(Text, TEXT("sko"), TEXT("Shoes"), OutTags);
    AddTagIfContains(Text, TEXT("stövel"), TEXT("Boots"), OutTags);
    AddTagIfContains(Text, TEXT("käng"), TEXT("Boots"), OutTags);
    AddTagIfContains(Text, TEXT("handsk"), TEXT("Gloves"), OutTags);
    AddTagIfContains(Text, TEXT("vante"), TEXT("Gloves"), OutTags);
    AddTagIfContains(Text, TEXT("stickad mössa"), TEXT("KnitCap"), OutTags);
    AddTagIfContains(Text, TEXT("yllemössa"), TEXT("KnitCap"), OutTags);
    AddTagIfContains(Text, TEXT("pälsmössa"), TEXT("FurHat"), OutTags);
    AddTagIfContains(Text, TEXT("keps"), TEXT("Cap"), OutTags);
    AddTagIfContains(Text, TEXT("hatt"), TEXT("Hat"), OutTags);
    AddTagIfContains(Text, TEXT("mössa"), TEXT("Cap"), OutTags);
    AddTagIfContains(Text, TEXT("huva"), TEXT("Hood"), OutTags);

    AddTagIfContains(Text, TEXT("lång"), TEXT("Long"), OutTags);
    AddTagIfContains(Text, TEXT("long"), TEXT("Long"), OutTags);
    AddTagIfContains(Text, TEXT("kort"), TEXT("Short"), OutTags);
    AddTagIfContains(Text, TEXT("short"), TEXT("Short"), OutTags);
    AddTagIfContains(Text, TEXT("ylle"), TEXT("Wool"), OutTags);
    AddTagIfContains(Text, TEXT("ull"), TEXT("Wool"), OutTags);
    AddTagIfContains(Text, TEXT("bomull"), TEXT("Cotton"), OutTags);
    AddTagIfContains(Text, TEXT("denim"), TEXT("Denim"), OutTags);
    AddTagIfContains(Text, TEXT("syntet"), TEXT("Synthetic"), OutTags);
    AddTagIfContains(Text, TEXT("nylon"), TEXT("Synthetic"), OutTags);
    AddTagIfContains(Text, TEXT("skinn"), TEXT("Leather"), OutTags);
    AddTagIfContains(Text, TEXT("läder"), TEXT("Leather"), OutTags);

    // Face descriptions used in Swedish witness statements.
    AddTagIfContains(Text, TEXT("rektangul"), TEXT("RectangularFace"), OutTags);
    AddTagIfContains(Text, TEXT("fyrkant"), TEXT("SquareFace"), OutTags);
    AddTagIfContains(Text, TEXT("runt ansikte"), TEXT("RoundFace"), OutTags);
    AddTagIfContains(Text, TEXT("rund ansikts"), TEXT("RoundFace"), OutTags);
    AddTagIfContains(Text, TEXT("ovalt"), TEXT("OvalFace"), OutTags);
    AddTagIfContains(Text, TEXT("smalt ansikte"), TEXT("NarrowFace"), OutTags);
    AddTagIfContains(Text, TEXT("brett ansikte"), TEXT("WideFace"), OutTags);
    AddTagIfContains(Text, TEXT("markerade kind"), TEXT("MarkedCheekbones"), OutTags);
    AddTagIfContains(Text, TEXT("höga kind"), TEXT("MarkedCheekbones"), OutTags);
    AddTagIfContains(Text, TEXT("framskjutet hak"), TEXT("ProjectedJaw"), OutTags);
    AddTagIfContains(Text, TEXT("kraftigt hak"), TEXT("StrongJaw"), OutTags);
    AddTagIfContains(Text, TEXT("stor näsa"), TEXT("LargeNose"), OutTags);
    AddTagIfContains(Text, TEXT("lång näsa"), TEXT("LongNose"), OutTags);
    AddTagIfContains(Text, TEXT("smal näsa"), TEXT("NarrowNose"), OutTags);
    AddTagIfContains(Text, TEXT("bred näsa"), TEXT("WideNose"), OutTags);
    AddTagIfContains(Text, TEXT("liten näsa"), TEXT("SmallNose"), OutTags);
    AddTagIfContains(Text, TEXT("tunna läpp"), TEXT("ThinLips"), OutTags);
    AddTagIfContains(Text, TEXT("smala läpp"), TEXT("ThinLips"), OutTags);
    AddTagIfContains(Text, TEXT("fylliga läpp"), TEXT("FullLips"), OutTags);
    AddTagIfContains(Text, TEXT("raka ögonbryn"), TEXT("StraightBrows"), OutTags);
    AddTagIfContains(Text, TEXT("stirrande blick"), TEXT("StaringEyes"), OutTags);

    AddTagIfContains(Text, TEXT("blond"), TEXT("Blond"), OutTags);
    AddTagIfContains(Text, TEXT("ljushår"), TEXT("Blond"), OutTags);
    AddTagIfContains(Text, TEXT("brunhår"), TEXT("Brown"), OutTags);
    AddTagIfContains(Text, TEXT("mörkhår"), TEXT("Dark"), OutTags);
    AddTagIfContains(Text, TEXT("svarthår"), TEXT("Black"), OutTags);
    AddTagIfContains(Text, TEXT("gråhår"), TEXT("Grey"), OutTags);
    AddTagIfContains(Text, TEXT("vithår"), TEXT("White"), OutTags);
    AddTagIfContains(Text, TEXT("rödhår"), TEXT("Red"), OutTags);
    AddTagIfContains(Text, TEXT("halvlång"), TEXT("MediumLength"), OutTags);
    AddTagIfContains(Text, TEXT("lockigt"), TEXT("Curly"), OutTags);
    AddTagIfContains(Text, TEXT("krulligt"), TEXT("Curly"), OutTags);
    AddTagIfContains(Text, TEXT("vågigt"), TEXT("Wavy"), OutTags);
    AddTagIfContains(Text, TEXT("rakt hår"), TEXT("Straight"), OutTags);
    AddTagIfContains(Text, TEXT("tunnhår"), TEXT("Receding"), OutTags);
    AddTagIfContains(Text, TEXT("hårfäste"), TEXT("Receding"), OutTags);
    AddTagIfContains(Text, TEXT("mustasch"), TEXT("Mustache"), OutTags);
    AddTagIfContains(Text, TEXT("skägg"), TEXT("Beard"), OutTags);
    AddTagIfContains(Text, TEXT("stubb"), TEXT("Stubble"), OutTags);
    AddTagIfContains(Text, TEXT("glasögon"), TEXT("Glasses"), OutTags);
    AddTagIfContains(Text, TEXT("solglasögon"), TEXT("Sunglasses"), OutTags);
    AddTagIfContains(Text, TEXT("metallbåge"), TEXT("MetalFrame"), OutTags);
    AddTagIfContains(Text, TEXT("svart båge"), TEXT("BlackFrame"), OutTags);
    AddTagIfContains(Text, TEXT("halsduk"), TEXT("Scarf"), OutTags);
    AddTagIfContains(Text, TEXT("sjal"), TEXT("Scarf"), OutTags);
}

FName EnumLeafTag(const FString& QualifiedName)
{
    FString Prefix;
    FString Leaf;
    return QualifiedName.Split(TEXT("::"), &Prefix, &Leaf,
        ESearchCase::CaseSensitive, ESearchDir::FromEnd)
        ? FName(*Leaf) : FName(*QualifiedName);
}

float ConfidenceObscurity(const ETMOPHistoricalConfidence Confidence)
{
    switch (Confidence)
    {
    case ETMOPHistoricalConfidence::Reconstructed: return 0.15f;
    case ETMOPHistoricalConfidence::Inferred: return 0.30f;
    case ETMOPHistoricalConfidence::Speculative: return 0.55f;
    default: return 0.0f;
    }
}

bool IsCompatible(const FTMOPAppearanceAssetRow& Asset,
    const FTMOPPersonProfileRow& Profile, const ETMOPBodyBuild Build)
{
    if (Asset.Gender != ETMOPPersonGender::Unknown &&
        Profile.Gender != ETMOPPersonGender::Unknown &&
        Asset.Gender != Profile.Gender) return false;
    if (!Asset.CompatibleBodyBuilds.IsEmpty() &&
        !Asset.CompatibleBodyBuilds.Contains(Build)) return false;
    if (Profile.AgeAtEvent > 0 &&
        (Profile.AgeAtEvent < Asset.MinimumAge ||
         (Asset.MaximumAge > 0 && Profile.AgeAtEvent > Asset.MaximumAge))) return false;
    return Asset.EarliestYear <= 1986 && Asset.LatestYear >= 1986;
}

void AddEvidenceTags(const FTMOPAppearanceSlot& Slot, TSet<FName>& OutTags)
{
    if (!Slot.NormalizedValue.IsNone()) OutTags.Add(Slot.NormalizedValue);
    for (const FName Tag : Slot.Tags) if (!Tag.IsNone()) OutTags.Add(Tag);
    AddFreeTextTags(Slot.OriginalText, OutTags);
}

FTMOPResolvedFaceMorphs GenerateFaceMorphs(
    const FTMOPPersonProfileRow& Profile, const int32 Seed)
{
    FTMOPResolvedFaceMorphs Result;
    if (Profile.AppearanceProfile.GenerationMode ==
        ETMOPAppearanceGenerationMode::MetaHuman)
        return Result;
    const bool bHasEvidence =
        UTMOPAppearanceResolver::IsAppearanceSlotKnown(Profile.FaceShape) ||
        UTMOPAppearanceResolver::IsAppearanceSlotKnown(Profile.Nose) ||
        !Profile.AppearanceProfile.Face.CatalogId.IsNone() ||
        !Profile.AppearanceProfile.Face.MeshOverride.IsNull();
    const bool bGenerateNeutral = Profile.AppearanceProfile.UnknownPartStyle ==
        ETMOPUnknownAppearanceStyle::Neutral;
    if (!bHasEvidence && !bGenerateNeutral) return Result;

    FRandomStream FaceRandom(Seed ^ 0x4f1bbcdc);
    auto Variation = [&FaceRandom]()
    {
        return FaceRandom.FRandRange(-0.18f, 0.18f);
    };
    Result.FaceWidth = Variation();
    Result.JawWidth = Variation();
    Result.JawProjection = Variation();
    Result.CheekboneProminence = Variation();
    Result.NoseWidth = Variation();
    Result.NoseLength = Variation();
    Result.BrowHeight = Variation();
    Result.EyeSpacing = Variation();
    Result.LipThickness = Variation();
    Result.Age = Profile.AgeAtEvent > 0
        ? FMath::Clamp((Profile.AgeAtEvent - 20.0f) / 60.0f, 0.0f, 1.0f)
        : 0.30f;

    TSet<FName> Tags;
    AddEvidenceTags(Profile.FaceShape, Tags);
    AddEvidenceTags(Profile.Nose, Tags);
    if (Tags.Contains(TEXT("RectangularFace")))
    { Result.FaceWidth = 0.18f; Result.JawWidth = 0.25f; }
    if (Tags.Contains(TEXT("SquareFace")))
    { Result.FaceWidth = 0.28f; Result.JawWidth = 0.42f; }
    if (Tags.Contains(TEXT("RoundFace")))
    { Result.FaceWidth = 0.38f; Result.JawWidth = 0.08f; }
    if (Tags.Contains(TEXT("OvalFace")))
    { Result.FaceWidth = -0.08f; Result.JawWidth = -0.12f; }
    if (Tags.Contains(TEXT("NarrowFace"))) Result.FaceWidth = -0.38f;
    if (Tags.Contains(TEXT("WideFace"))) Result.FaceWidth = 0.38f;
    if (Tags.Contains(TEXT("StrongJaw"))) Result.JawWidth = 0.48f;
    if (Tags.Contains(TEXT("ProjectedJaw"))) Result.JawProjection = 0.48f;
    if (Tags.Contains(TEXT("MarkedCheekbones")))
        Result.CheekboneProminence = 0.50f;
    if (Tags.Contains(TEXT("LargeNose")))
    { Result.NoseWidth = 0.38f; Result.NoseLength = 0.28f; }
    if (Tags.Contains(TEXT("LongNose"))) Result.NoseLength = 0.42f;
    if (Tags.Contains(TEXT("NarrowNose"))) Result.NoseWidth = -0.35f;
    if (Tags.Contains(TEXT("WideNose"))) Result.NoseWidth = 0.40f;
    if (Tags.Contains(TEXT("SmallNose")))
    { Result.NoseWidth = -0.30f; Result.NoseLength = -0.22f; }
    if (Tags.Contains(TEXT("ThinLips"))) Result.LipThickness = -0.48f;
    if (Tags.Contains(TEXT("FullLips"))) Result.LipThickness = 0.45f;
    return Result;
}

void CopyAsset(const FTMOPAppearanceAssetRow& Asset,
    FTMOPResolvedAppearancePart& Out)
{
    Out.CatalogId = Asset.CatalogId;
    Out.Mesh = Asset.Mesh;
    Out.Groom = Asset.Groom;
    Out.GroomBinding = Asset.GroomBinding;
    Out.StaticMesh = Asset.StaticMesh;
    Out.AttachmentSocket = Asset.AttachmentSocket;
    Out.AttachmentTransform = Asset.AttachmentTransform;
    Out.HeadAccessoryFit = Asset.HeadAccessoryFit;
    Out.Material = Asset.Material;
    Out.SurfaceType = Asset.SurfaceType;
    Out.SurfaceMaterialSlotNames = Asset.SurfaceMaterialSlotNames;
    Out.PrimaryColor = Asset.DefaultPrimaryColor;
    Out.SecondaryColor = Asset.DefaultSecondaryColor;
    Out.bUsesObscuredFallback = Asset.bObscuredFallback;
    Out.HiddenBodyRegions = Asset.HiddenBodyRegions;
}

const FTMOPAppearanceAssetRow* PickWeighted(
    const TArray<const FTMOPAppearanceAssetRow*>& Candidates,
    FRandomStream& Random)
{
    float Total = 0.0f;
    for (const FTMOPAppearanceAssetRow* Candidate : Candidates)
        if (Candidate != nullptr) Total += FMath::Max(0.0f, Candidate->SelectionWeight);
    if (Total <= 0.0f) return nullptr;
    float Choice = Random.FRandRange(0.0f, Total);
    for (const FTMOPAppearanceAssetRow* Candidate : Candidates)
        if (Candidate != nullptr && Candidate->SelectionWeight > 0.0f)
        {
            Choice -= Candidate->SelectionWeight;
            if (Choice <= 0.0f) return Candidate;
        }
    return Candidates.IsEmpty() ? nullptr : Candidates.Last();
}

bool SupportsFabricSurface(const ETMOPAppearancePartType PartType)
{
    return PartType == ETMOPAppearancePartType::Outerwear ||
        PartType == ETMOPAppearancePartType::UpperBody ||
        PartType == ETMOPAppearancePartType::Trousers ||
        PartType == ETMOPAppearancePartType::Footwear ||
        PartType == ETMOPAppearancePartType::Gloves ||
        PartType == ETMOPAppearancePartType::Scarf;
}

bool IsProtectedUniformTagSet(const TSet<FName>& Tags)
{
    return Tags.Contains(TEXT("Police")) || Tags.Contains(TEXT("Polis")) ||
        Tags.Contains(TEXT("Guard")) || Tags.Contains(TEXT("Vakt")) ||
        Tags.Contains(TEXT("Security")) || Tags.Contains(TEXT("Uniform")) ||
        Tags.Contains(TEXT("Ordningsvakt"));
}

ETMOPClothingSurfaceType InferFabricSurface(const TSet<FName>& Tags,
    const ETMOPAppearancePartType PartType)
{
    if (Tags.Contains(TEXT("Leather")) ||
        Tags.Contains(TEXT("LeatherJacket")))
        return ETMOPClothingSurfaceType::Leather;
    if (Tags.Contains(TEXT("Quilted")))
        return ETMOPClothingSurfaceType::Quilted;
    if (Tags.Contains(TEXT("Denim")) || Tags.Contains(TEXT("Jeans")))
        return ETMOPClothingSurfaceType::Denim;
    if (Tags.Contains(TEXT("Wool")) || Tags.Contains(TEXT("KnitCap")))
        return ETMOPClothingSurfaceType::Wool;
    if (Tags.Contains(TEXT("Synthetic")) || Tags.Contains(TEXT("Parka")) ||
        Tags.Contains(TEXT("SailingJacket")))
        return ETMOPClothingSurfaceType::Synthetic;
    if (Tags.Contains(TEXT("Cotton")) || Tags.Contains(TEXT("Shirt")))
        return ETMOPClothingSurfaceType::Cotton;
    if (PartType == ETMOPAppearancePartType::Footwear)
        return ETMOPClothingSurfaceType::Leather;
    if (Tags.Contains(TEXT("Coat")) || Tags.Contains(TEXT("Sweater")))
        return ETMOPClothingSurfaceType::Wool;
    return ETMOPClothingSurfaceType::Cotton;
}

FName BodyBuildTag(const ETMOPBodyBuild Build)
{
    switch (Build)
    {
    case ETMOPBodyBuild::Thin: return TEXT("Thin");
    case ETMOPBodyBuild::Slim: return TEXT("Slim");
    case ETMOPBodyBuild::Average: return TEXT("Average");
    case ETMOPBodyBuild::Athletic: return TEXT("Athletic");
    case ETMOPBodyBuild::Strong: return TEXT("Strong");
    case ETMOPBodyBuild::Heavy: return TEXT("Heavy");
    default: return NAME_None;
    }
}
}

bool UTMOPAppearanceResolver::IsAppearanceSlotKnown(
    const FTMOPAppearanceSlot& Slot)
{
    return !Slot.OriginalText.TrimStartAndEnd().IsEmpty() ||
        !Slot.NormalizedValue.IsNone() || !Slot.Tags.IsEmpty();
}

TArray<FName> UTMOPAppearanceResolver::GetNormalizedEvidenceTags(
    const FTMOPAppearanceSlot& Slot)
{
    TSet<FName> UniqueTags;
    AddEvidenceTags(Slot, UniqueTags);
    TArray<FName> Result = UniqueTags.Array();
    Result.Sort(FNameLexicalLess());
    return Result;
}

FName UTMOPAppearanceResolver::GetStandardFaceCatalogId(
    const ETMOPPersonGender Gender, const int32 AgeAtEvent)
{
    // Authored likenesses are selected before this fallback function.
    // Unknown gender uses the user's male-30 presentation default.
    if (Gender != ETMOPPersonGender::Male &&
        Gender != ETMOPPersonGender::Female)
        return TEXT("FACE_STANDARD_MALE_30");

    const TCHAR* GenderName = Gender == ETMOPPersonGender::Female
        ? TEXT("FEMALE") : TEXT("MALE");
    // Unknown age: 30. Known age: nearest of the other three authored
    // ages (18, 45, 65), with midpoint ties going to the older variant.
    int32 StandardAge = 30;
    if (AgeAtEvent > 0)
    {
        if (AgeAtEvent <= 31) StandardAge = 18;
        else if (AgeAtEvent <= 54) StandardAge = 45;
        else StandardAge = 65;
    }

    return FName(*FString::Printf(
        TEXT("FACE_STANDARD_%s_%d"), GenderName, StandardAge));
}

FTMOPResolvedAppearancePart UTMOPAppearanceResolver::ResolvePart(
    const FTMOPPersonProfileRow& Profile, UDataTable* AssetCatalog,
    const ETMOPAppearancePartType PartType,
    const FTMOPAppearancePartChoice& Override,
    const TArray<FTMOPAppearanceSlot>& Evidence,
    const FName UnknownCatalogId, const bool bKnownAbsent,
    FRandomStream& Random, TArray<FString>& Diagnostics)
{
    FTMOPResolvedAppearancePart Result;
    Result.PartType = PartType;
    const bool bExplicitAsset = !Override.CatalogId.IsNone() ||
        !Override.MeshOverride.IsNull() || !Override.StaticMeshOverride.IsNull() ||
        !Override.GroomOverride.IsNull();
    if (Override.bHidden || (bKnownAbsent && !bExplicitAsset))
    {
        Result.bIntentionallyEmpty = true;
        return Result;
    }

    bool bKnown = false;
    float EvidenceObscurity = 0.0f;
    TSet<FName> EvidenceTags;
    for (const FTMOPAppearanceSlot& Slot : Evidence)
    {
        bKnown |= IsAppearanceSlotKnown(Slot);
        if (IsAppearanceSlotKnown(Slot))
            EvidenceObscurity = FMath::Max(
                EvidenceObscurity, ConfidenceObscurity(Slot.Confidence));
        AddEvidenceTags(Slot, EvidenceTags);
    }
    Result.bSourceWasUnknown = !bKnown;
    Result.ObscurityAmount = bKnown ? EvidenceObscurity : 1.0f;
    const bool bHasExplicitOverride = !Override.CatalogId.IsNone() ||
        !Override.MeshOverride.IsNull() || !Override.StaticMeshOverride.IsNull() ||
        !Override.GroomOverride.IsNull();
    if (!bKnown && !bHasExplicitOverride &&
        PartType != ETMOPAppearancePartType::Body &&
        Profile.AppearanceProfile.UnknownPartStyle ==
            ETMOPUnknownAppearanceStyle::Hidden)
    {
        Result.bIntentionallyEmpty = true;
        Result.ObscurityAmount = 0.0f;
        return Result;
    }

    if (bHasExplicitOverride)
    {
        // TMOP_HEADWEAR_GENDER_REMAP_20261203: older person records can keep
        // their original hat IDs; use the sex-fitted Static Mesh if available.
        FName SelectedCatalogId = Override.CatalogId;
        if (PartType == ETMOPAppearancePartType::Headwear &&
            !SelectedCatalogId.IsNone() && IsValid(AssetCatalog))
        {
            struct FHatGenderPair { const TCHAR* Male; const TCHAR* Female; };
            const FHatGenderPair Variants[] = {
                { TEXT("CAP_DARKBLUE_01"), TEXT("CAP_DARKBLUE_FEMALE_01") },
                { TEXT("KNIT_CAP_BLACK_01"), TEXT("KNIT_CAP_BLACK_FEMALE_01") },
                { TEXT("KNIT_CAP_DARKBLUE_01"), TEXT("KNIT_CAP_DARKBLUE_FEMALE_01") },
                { TEXT("beanie1"), TEXT("KNIT_CAP_BLACK_FEMALE_01") },
                { TEXT("beanie2"), TEXT("BEANIE2_FEMALE_BLACK_01") },
                { TEXT("beret"), TEXT("BERET_FEMALE_BLACK_01") },
                { TEXT("BERET_RED_01"), TEXT("BERET_FEMALE_RED_01") },
                { TEXT("BERET_DARKBLUE_01"), TEXT("BERET_FEMALE_DARKBLUE_01") },
                { TEXT("FUR_HAT_DARKBROWN_01"), TEXT("FUR_HAT_DARKBROWN_FEMALE_01") },
                { TEXT("POLICE_HAT"), TEXT("POLICE_HAT_FEMALE") },
                { TEXT("ABAB_v\u00E4ktare_basker"), TEXT("ABAB_VAKTARE_BASKER_FEMALE") },
                { TEXT("mossaoronlappar"), TEXT("MOSSA_ORONLAPPAR_FEMALE_BLACK_01") },
                { TEXT("MATCH_MOSSAORONLAPPAR_BROWN"), TEXT("MOSSA_ORONLAPPAR_FEMALE_BROWN_01") },
                { TEXT("toppluvatofs"), TEXT("TOPPLUVA_TOFS_FEMALE_BLACK_01") },
            };
            for (const FHatGenderPair& Pair : Variants)
            {
                const bool bFemaleToMale = Profile.Gender == ETMOPPersonGender::Male &&
                    SelectedCatalogId == FName(Pair.Female);
                const bool bMaleToFemale = Profile.Gender == ETMOPPersonGender::Female &&
                    SelectedCatalogId == FName(Pair.Male);
                if (!bFemaleToMale && !bMaleToFemale) continue;
                const FName AlternativeId(bMaleToFemale ? Pair.Female : Pair.Male);
                const FTMOPAppearanceAssetRow* Alternative =
                    AssetCatalog->FindRow<FTMOPAppearanceAssetRow>(
                        AlternativeId, TEXT("TMOP headwear gender counterpart"), false);
                if (Alternative && Alternative->PartType == ETMOPAppearancePartType::Headwear &&
                    !Alternative->StaticMesh.IsNull() &&
                    Alternative->StaticMesh.LoadSynchronous() != nullptr)
                {
                    Diagnostics.Add(FString::Printf(TEXT(
                        "Headwear gender-fitting: '%s' replaced with '%s'."),
                        *SelectedCatalogId.ToString(), *AlternativeId.ToString()));
                    SelectedCatalogId = AlternativeId;
                }
                break;
            }
        }
        Result.CatalogId = SelectedCatalogId;
        Result.Mesh = Override.MeshOverride;
        Result.Groom = Override.GroomOverride;
        Result.GroomBinding = Override.GroomBindingOverride;
        Result.StaticMesh = Override.StaticMeshOverride;
        Result.AttachmentSocket = Override.AttachmentSocket;
        Result.AttachmentTransform = Override.AttachmentTransform;
        Result.Material = Override.MaterialOverride;
        Result.PrimaryColor = Override.PrimaryColor;
        Result.SecondaryColor = Override.SecondaryColor;
    }

    if (PartType == ETMOPAppearancePartType::Hair && !Result.StaticMesh.IsNull())
    {
        Diagnostics.Add(TEXT("Hair StaticMeshOverride is ignored; use a skeletal MeshOverride or a hair catalog row with Mesh."));
        Result.StaticMesh.Reset();
    }

    const bool bNeedsCatalogLookup = Result.Mesh.IsNull() &&
        Result.StaticMesh.IsNull() && Result.Groom.IsNull();
    if (IsValid(AssetCatalog) &&
        AssetCatalog->GetRowStruct() == FTMOPAppearanceAssetRow::StaticStruct() &&
        bNeedsCatalogLookup)
    {
        if (!Result.CatalogId.IsNone())
        {
            const FName RequestedCatalogId = Result.CatalogId;
            const FTMOPAppearanceAssetRow* Exact =
                AssetCatalog->FindRow<FTMOPAppearanceAssetRow>(
                    RequestedCatalogId, TEXT("TMOP exact appearance lookup"), false);
            if (Exact != nullptr && Exact->PartType == PartType &&
                HasUsableGeometry(*Exact))
                CopyAsset(*Exact, Result);
            else
            {
                Diagnostics.Add(FString::Printf(TEXT(
                    "Requested %s catalog row '%s' is missing, empty, or has the wrong part type."),
                    *UEnum::GetValueAsString(PartType),
                    *RequestedCatalogId.ToString()));
                Result.CatalogId = NAME_None;
            }
        }

        if (Result.CatalogId.IsNone() && bKnown)
        {
            int32 BestScore = INDEX_NONE;
            TArray<const FTMOPAppearanceAssetRow*> Best;
            for (const FName RowName : AssetCatalog->GetRowNames())
            {
                const FTMOPAppearanceAssetRow* Asset =
                    AssetCatalog->FindRow<FTMOPAppearanceAssetRow>(
                        RowName, TEXT("TMOP appearance matching"), false);
                if (Asset == nullptr || Asset->PartType != PartType ||
                    Asset->SelectionWeight <= 0.0f ||
                    Asset->Tags.Contains(TEXT("PendingAsset")) ||
                    !HasUsableGeometry(*Asset) ||
                    Asset->bObscuredFallback ||
                    !IsCompatible(*Asset, Profile, Profile.GetResolvedBodyBuild())) continue;
                int32 Score = 0;
                static const TSet<FName> HairColours = { TEXT("Blond"), TEXT("DarkBlond"),
                    TEXT("Cendre"), TEXT("Brown"), TEXT("DarkBrown"), TEXT("Dark"),
                    TEXT("Black"), TEXT("BlueBlack"), TEXT("Red"), TEXT("Grey"),
                    TEXT("White"), TEXT("SaltAndPepper") };
                for (const FName Tag : Asset->Tags)
                    if (EvidenceTags.Contains(Tag) &&
                        !((PartType == ETMOPAppearancePartType::Hair ||
                           PartType == ETMOPAppearancePartType::FacialHair) &&
                          HairColours.Contains(Tag))) ++Score;
                if (Score > BestScore) { BestScore = Score; Best.Reset(); Best.Add(Asset); }
                else if (Score == BestScore) Best.Add(Asset);
            }
            if (!Best.IsEmpty() && (BestScore > 0 || PartType == ETMOPAppearancePartType::Hair))
                if (const FTMOPAppearanceAssetRow* Picked = PickWeighted(Best, Random))
                    CopyAsset(*Picked, Result);
        }
    }

    if (Result.CatalogId.IsNone() && Result.Mesh.IsNull() &&
        Result.StaticMesh.IsNull() && Result.Groom.IsNull())
    {
        Result.CatalogId = UnknownCatalogId;
        Result.bUsesObscuredFallback = true;
        if (IsValid(AssetCatalog) && !UnknownCatalogId.IsNone())
            if (const FTMOPAppearanceAssetRow* Unknown =
                AssetCatalog->FindRow<FTMOPAppearanceAssetRow>(
                    UnknownCatalogId, TEXT("TMOP unknown appearance lookup"), false))
                if (Unknown->PartType == PartType && HasUsableGeometry(*Unknown))
                    CopyAsset(*Unknown, Result);
        Diagnostics.Add(FString::Printf(TEXT("%s uses fallback '%s'."),
            *UEnum::GetValueAsString(PartType), *UnknownCatalogId.ToString()));
    }
    if (Result.bUsesObscuredFallback)
        Result.ObscurityAmount = Result.bSourceWasUnknown
            ? 1.0f : FMath::Max(Result.ObscurityAmount, 0.65f);
    if (Profile.AppearanceProfile.UnknownPartStyle ==
        ETMOPUnknownAppearanceStyle::Neutral && Result.bSourceWasUnknown)
    {
        Result.bUsesObscuredFallback = false;
        Result.ObscurityAmount = 0.0f;
    }
    // Catalog geometry must not erase an explicit per-person material.
    if (!Override.MaterialOverride.IsNull())
    {
        Result.Material = Override.MaterialOverride;
        Result.PrimaryColor = Override.PrimaryColor;
        Result.SecondaryColor = Override.SecondaryColor;
    }
    // TMOP_APPEARANCE_V2_20261128: colour is independent of material choice.
    // NPCs with ordinary presets keep their catalog colour unless opted in.
    // Uses the existing FTMOPAppearancePartChoice.SecondaryColor alpha to mark
    // explicit player colour selection without migrating the huge People row.
    Result.bOverridePrimaryColor = Override.SecondaryColor.A < 0.0f;
    if (Result.bOverridePrimaryColor)
    {
        Result.PrimaryColor = Override.PrimaryColor;
        // Never forward the profile-only marker into material parameters.
        Result.SecondaryColor.A = 1.0f;
    }
    Result.bMaterialExplicitlyOverridden = !Override.MaterialOverride.IsNull();

    // Only infer a surface family; whether to use the new surface material
    // is decided later by AppearanceComponent. Bespoke police/guard material
    // assets and explicit per-person overrides remain authoritative.
    if (SupportsFabricSurface(PartType) && !Result.bUsesObscuredFallback)
    {
        TSet<FName> SurfaceTags = EvidenceTags;
        if (IsValid(AssetCatalog) && !Result.CatalogId.IsNone())
            if (const FTMOPAppearanceAssetRow* Asset =
                AssetCatalog->FindRow<FTMOPAppearanceAssetRow>(
                    Result.CatalogId, TEXT("TMOP surface classification"), false))
                for (const FName Tag : Asset->Tags)
                    SurfaceTags.Add(Tag);
        if (IsProtectedUniformTagSet(SurfaceTags))
            Result.SurfaceType = ETMOPClothingSurfaceType::PreserveCatalog;
        else if (Result.SurfaceType == ETMOPClothingSurfaceType::Automatic)
            Result.SurfaceType = InferFabricSurface(SurfaceTags, PartType);
    }
    return Result;
}

FName UTMOPAppearanceResolver::GetHairMaterialKey(
    const FTMOPAppearanceSlot& Evidence, const ETMOPHairColor Category)
{
    const FString Text = Evidence.OriginalText.ToLower();
    const TArray<FName> Tags = GetNormalizedEvidenceTags(Evidence);
    // Specific descriptions refine broad enum categories, but are not guesses.
    if (Tags.Contains(TEXT("SaltAndPepper")) || Text.Contains(TEXT("gråspräng")) ||
        Text.Contains(TEXT("grått inslag"))) return TEXT("SaltAndPepper");
    if (Tags.Contains(TEXT("BlueBlack")) || Text.Contains(TEXT("blåsvart"))) return TEXT("BlueBlack");
    if (Tags.Contains(TEXT("Cendre")) || Text.Contains(TEXT("cendré")) ||
        Text.Contains(TEXT("cendre")) || Text.Contains(TEXT("askblon"))) return TEXT("Cendre");
    if (Tags.Contains(TEXT("DarkBlond")) || Text.Contains(TEXT("mörkblon"))) return TEXT("DarkBlond");
    if (Category != ETMOPHairColor::Unknown && Category != ETMOPHairColor::Bald)
        return EnumLeafTag(UEnum::GetValueAsString(Category));
    for (const FName Key : { FName(TEXT("Black")), FName(TEXT("White")),
        FName(TEXT("Grey")), FName(TEXT("Red")), FName(TEXT("Brown")),
        FName(TEXT("Blond")), FName(TEXT("Dark")) })
        if (Tags.Contains(Key)) return Key;
    if (Text.Contains(TEXT("blond")) || Text.Contains(TEXT("blont")) ||
        Text.Contains(TEXT("ljus"))) return TEXT("Blond");
    return TEXT("Unknown");
}

FName UTMOPAppearanceResolver::GetDeterministicUnknownHairMaterialKey(
    const int32 AppearanceSeed, const int32 AgeAtEvent)
{
    // Use a separate stream so choosing a colour never changes hairstyle or
    // clothing selection elsewhere in the appearance resolver.
    FRandomStream Random(FMath::Max(1, AppearanceSeed ^ 0x48414952));
    const int32 Roll = Random.RandRange(0, 99);

    // Approximate, deliberately broad 1980s population distributions. Age is
    // used only when known; it must never overwrite explicit source evidence.
    if (AgeAtEvent >= 65)
    {
        if (Roll < 42) return TEXT("Grey");
        if (Roll < 57) return TEXT("White");
        if (Roll < 72) return TEXT("Dark");
        if (Roll < 84) return TEXT("Brown");
        if (Roll < 94) return TEXT("Blond");
        if (Roll < 98) return TEXT("Black");
        return TEXT("Red");
    }
    if (AgeAtEvent >= 50)
    {
        if (Roll < 28) return TEXT("Grey");
        if (Roll < 53) return TEXT("Dark");
        if (Roll < 73) return TEXT("Brown");
        if (Roll < 84) return TEXT("Blond");
        if (Roll < 94) return TEXT("Black");
        if (Roll < 97) return TEXT("White");
        return TEXT("Red");
    }

    if (Roll < 30) return TEXT("Dark");
    if (Roll < 55) return TEXT("Brown");
    if (Roll < 76) return TEXT("Blond");
    if (Roll < 94) return TEXT("Black");
    if (Roll < 98) return TEXT("Red");
    return TEXT("Grey");
}

bool UTMOPAppearanceResolver::ResolveAppearance(
    const FTMOPPersonProfileRow& Profile, UDataTable* AssetCatalog,
    FTMOPResolvedAppearance& OutAppearance)
{
    OutAppearance = FTMOPResolvedAppearance();
    OutAppearance.HeightCentimeters = Profile.GetResolvedHeightCentimeters();
    OutAppearance.Gender = Profile.Gender;
    OutAppearance.BodyBuild = Profile.GetResolvedBodyBuild();
    OutAppearance.ResolvedSeed = Profile.AppearanceProfile.AppearanceSeed > 0
        ? Profile.AppearanceProfile.AppearanceSeed
        : FMath::Max(1, static_cast<int32>(GetTypeHash(Profile.EntityId) & 0x7fffffff));
    FRandomStream Random(OutAppearance.ResolvedSeed);
    const FTMOPAppearanceProfile& A = Profile.AppearanceProfile;
    FTMOPAppearanceSlot BodyEvidence = Profile.BodyBuild;
    if (BodyEvidence.NormalizedValue.IsNone())
        BodyEvidence.NormalizedValue = BodyBuildTag(Profile.GetResolvedBodyBuild());
    FTMOPAppearanceSlot HairEvidence = Profile.Hair;
    if (HairEvidence.NormalizedValue.IsNone() &&
        Profile.HairColorCategory != ETMOPHairColor::Unknown)
        HairEvidence.NormalizedValue = EnumLeafTag(
            UEnum::GetValueAsString(Profile.HairColorCategory));
    FTMOPAppearanceSlot FacialHairEvidence = Profile.BeardOrMustache;
    if (FacialHairEvidence.NormalizedValue.IsNone() &&
        Profile.FacialHairCategory != ETMOPFacialHairType::Unknown)
        FacialHairEvidence.NormalizedValue = EnumLeafTag(
            UEnum::GetValueAsString(Profile.FacialHairCategory));
    FTMOPAppearanceSlot OuterwearEvidence = Profile.JacketOrCoat;
    if (OuterwearEvidence.NormalizedValue.IsNone() &&
        Profile.OuterwearCategory != ETMOPOuterwearType::Unknown)
        OuterwearEvidence.NormalizedValue = EnumLeafTag(
            UEnum::GetValueAsString(Profile.OuterwearCategory));
    FTMOPAppearanceSlot HeadwearEvidence = Profile.Headwear;
    if (HeadwearEvidence.NormalizedValue.IsNone() &&
        Profile.HeadwearCategory != ETMOPHeadwearType::Unknown)
        HeadwearEvidence.NormalizedValue = EnumLeafTag(
            UEnum::GetValueAsString(Profile.HeadwearCategory));
    FTMOPAppearanceSlot GlovesEvidence;
    const FString OtherText = Profile.OtherCharacteristics.OriginalText;
    if (OtherText.Contains(TEXT("handsk"), ESearchCase::IgnoreCase) ||
        OtherText.Contains(TEXT("vante"), ESearchCase::IgnoreCase))
        GlovesEvidence = Profile.OtherCharacteristics;

    // Gender-specific fallback meshes must be configured in the asset catalog.
    // Keep the neutral ID for profiles whose gender is unspecified.
    FName BodyFallbackId(TEXT("UNKNOWN_BODY_STANDARD"));
    if (Profile.Gender == ETMOPPersonGender::Male)
        BodyFallbackId = TEXT("UNKNOWN_BODY_STANDARD_male");
    else if (Profile.Gender == ETMOPPersonGender::Female)
        BodyFallbackId = TEXT("UNKNOWN_BODY_STANDARD_female");
    OutAppearance.Body = ResolvePart(Profile, AssetCatalog,
        ETMOPAppearancePartType::Body, A.Body,
        { BodyEvidence }, BodyFallbackId, false,
        Random, OutAppearance.Diagnostics);
    // Missing build evidence means a normal average body, not an anonymised body.
    OutAppearance.Body.bUsesObscuredFallback = false;
    FTMOPAppearancePartChoice FaceChoice = A.Face;
    const bool bHasExplicitFace = !FaceChoice.CatalogId.IsNone() ||
        !FaceChoice.MeshOverride.IsNull() || !FaceChoice.StaticMeshOverride.IsNull();
    const bool bUsesBespokeHeadFlow =
        A.GenerationMode == ETMOPAppearanceGenerationMode::MetaHuman ||
        A.bUseMetaHumanHybridHead;
    const FName StandardFaceCatalogId = bHasExplicitFace || bUsesBespokeHeadFlow
        ? NAME_None
        : GetStandardFaceCatalogId(Profile.Gender, Profile.AgeAtEvent > 0
            ? Profile.AgeAtEvent : (Profile.BirthYear > 0 ? FMath::Max(0, 1986 - Profile.BirthYear) : 0));
    if (!StandardFaceCatalogId.IsNone())
    {
        FaceChoice.CatalogId = StandardFaceCatalogId;
        OutAppearance.Diagnostics.Add(FString::Printf(TEXT(
            "No bespoke face assigned; using standard head '%s'."),
            *StandardFaceCatalogId.ToString()));
    }
    OutAppearance.Face = ResolvePart(Profile, AssetCatalog,
        ETMOPAppearancePartType::Face, FaceChoice,
        { Profile.FaceShape, Profile.Nose }, A.UnknownFaceCatalogId, false,
        Random, OutAppearance.Diagnostics);
    if (!StandardFaceCatalogId.IsNone() &&
        OutAppearance.Face.CatalogId == StandardFaceCatalogId &&
        !OutAppearance.Face.bUsesObscuredFallback)
        OutAppearance.Face.ObscurityAmount = 0.0f;
    // An explicitly assigned face is an authored likeness, independent of
    // whether the historical face-description evidence fields are populated.
    if (bHasExplicitFace && !OutAppearance.Face.bUsesObscuredFallback &&
        (!OutAppearance.Face.Mesh.IsNull() || !OutAppearance.Face.StaticMesh.IsNull()))
        OutAppearance.Face.ObscurityAmount = 0.0f;
    OutAppearance.Hair = ResolvePart(Profile, AssetCatalog,
        ETMOPAppearancePartType::Hair, A.Hair, { HairEvidence },
        TEXT("UNKNOWN_HAIR_OBSCURED"), Profile.HairColorCategory == ETMOPHairColor::Bald,
        Random, OutAppearance.Diagnostics);
    const bool bNoFacialHair =
        Profile.FacialHairCategory == ETMOPFacialHairType::None ||
        (Profile.FacialHairCategory == ETMOPFacialHairType::Unknown &&
         !IsAppearanceSlotKnown(FacialHairEvidence));
    OutAppearance.FacialHair = ResolvePart(Profile, AssetCatalog,
        ETMOPAppearancePartType::FacialHair, A.FacialHair,
        { FacialHairEvidence }, NAME_None, bNoFacialHair,
        Random, OutAppearance.Diagnostics);
    OutAppearance.Outerwear = ResolvePart(Profile, AssetCatalog,
        ETMOPAppearancePartType::Outerwear, A.Outerwear, { OuterwearEvidence },
        A.UnknownOuterwearCatalogId, Profile.OuterwearCategory == ETMOPOuterwearType::None,
        Random, OutAppearance.Diagnostics);
    OutAppearance.UpperBody = ResolvePart(Profile, AssetCatalog,
        ETMOPAppearancePartType::UpperBody, A.UpperBody, { Profile.ShirtOrSweater },
        A.UnknownUpperBodyCatalogId, false, Random, OutAppearance.Diagnostics);
    OutAppearance.Trousers = ResolvePart(Profile, AssetCatalog,
        ETMOPAppearancePartType::Trousers, A.Trousers, { Profile.Trousers },
        A.UnknownTrousersCatalogId, false, Random, OutAppearance.Diagnostics);
    OutAppearance.Footwear = ResolvePart(Profile, AssetCatalog,
        ETMOPAppearancePartType::Footwear, A.Footwear, { Profile.Shoes },
        A.UnknownFootwearCatalogId, false, Random, OutAppearance.Diagnostics);
    OutAppearance.Gloves = ResolvePart(Profile, AssetCatalog,
        ETMOPAppearancePartType::Gloves, A.Gloves, { GlovesEvidence },
        TEXT("UNKNOWN_GLOVES_OBSCURED"), false, Random, OutAppearance.Diagnostics);
    OutAppearance.Headwear = ResolvePart(Profile, AssetCatalog,
        ETMOPAppearancePartType::Headwear, A.Headwear, { HeadwearEvidence },
        TEXT("UNKNOWN_HEADWEAR_OBSCURED"), Profile.HeadwearCategory == ETMOPHeadwearType::None,
        Random, OutAppearance.Diagnostics);
    OutAppearance.Scarf = ResolvePart(Profile, AssetCatalog,
        ETMOPAppearancePartType::Scarf, A.Scarf, { Profile.Scarf },
        NAME_None, !IsAppearanceSlotKnown(Profile.Scarf),
        Random, OutAppearance.Diagnostics);
    OutAppearance.Glasses = ResolvePart(Profile, AssetCatalog,
        ETMOPAppearancePartType::Glasses, A.Glasses, { Profile.Glasses },
        NAME_None, !IsAppearanceSlotKnown(Profile.Glasses),
        Random, OutAppearance.Diagnostics);
    OutAppearance.FaceMorphs = GenerateFaceMorphs(
        Profile, OutAppearance.ResolvedSeed);
    // The standard meshes already contain their authored age in the Basis.
    // Applying the legacy generic TMOP_Age morph here would age them twice.
    if (!StandardFaceCatalogId.IsNone())
        OutAppearance.FaceMorphs.Age = 0.0f;
    if (A.GenerationMode == ETMOPAppearanceGenerationMode::MetaHuman &&
        !A.bUseMetaHumanHybridHead)
    {
        OutAppearance.bUsesBespokeMetaHuman = true;
        auto PreserveBespokePart = [](FTMOPResolvedAppearancePart& Part,
            const ETMOPAppearancePartType Type)
        {
            Part = FTMOPResolvedAppearancePart();
            Part.PartType = Type;
            Part.CatalogId = TEXT("METAHUMAN_BESPOKE");
            Part.bIntentionallyEmpty = true;
        };
        PreserveBespokePart(OutAppearance.Body, ETMOPAppearancePartType::Body);
        PreserveBespokePart(OutAppearance.Face, ETMOPAppearancePartType::Face);
        PreserveBespokePart(OutAppearance.Hair, ETMOPAppearancePartType::Hair);
        PreserveBespokePart(OutAppearance.FacialHair,
            ETMOPAppearancePartType::FacialHair);
    }
    return true;
}
