#pragma once

// 장비 창 · 보상 창이 같이 쓰는 글꼴 · 색 · 소재와 위젯 만들기 도우미

#include "CoreMinimal.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/TextBlock.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"

namespace TGUI
{
	inline const TCHAR* TitleFontPath = TEXT("/Game/Taegeuk/UI/Fonts/F_SongMyung.F_SongMyung");
	inline const TCHAR* BodyFontPath = TEXT("/Game/Taegeuk/UI/Fonts/F_GowunBatang.F_GowunBatang");
	/** 대화창 글꼴 (11/17 QA 4단계 「촌장 폰트」 3번): Noto Serif KR 중간 굵기(SemiBold) */
	inline const TCHAR* DialogueFontPath = TEXT("/Game/Taegeuk/UI/Fonts/F_NotoSerifKR.F_NotoSerifKR");

	inline const TCHAR* PaperPath = TEXT("/Game/Taegeuk/UI/Textures/Frames/T_panel_paper.T_panel_paper");
	inline const TCHAR* LinePath = TEXT("/Game/Taegeuk/UI/Textures/Frames/T_button_line.T_button_line");
	inline const TCHAR* InkButtonPath = TEXT("/Game/Taegeuk/UI/Textures/Frames/T_button_ink.T_button_ink");
	inline const TCHAR* TagInkPath = TEXT("/Game/Taegeuk/UI/Textures/Frames/T_tag_ink.T_tag_ink");
	inline const TCHAR* DividerPath = TEXT("/Game/Taegeuk/UI/Textures/Frames/T_divider_ink.T_divider_ink");
	inline const TCHAR* KeycapPath = TEXT("/Game/Taegeuk/UI/Textures/Frames/T_keycap.T_keycap");
	inline const TCHAR* KeycapDarkPath = TEXT("/Game/Taegeuk/UI/Textures/Frames/T_keycap_dark.T_keycap_dark");
	inline const TCHAR* RingSlotPath = TEXT("/Game/Taegeuk/UI/Textures/Icons/T_ring_slot.T_ring_slot");
	inline const TCHAR* CheckPath = TEXT("/Game/Taegeuk/UI/Textures/Icons/T_check.T_check");
	inline const TCHAR* EnsoPath = TEXT("/Game/Taegeuk/UI/Textures/Icons/T_enso.T_enso");
	inline const TCHAR* DotPath = TEXT("/Game/Taegeuk/UI/Textures/Icons/T_dot.T_dot");
	inline const TCHAR* DiamondPath = TEXT("/Game/Taegeuk/UI/Textures/Icons/T_diamond.T_diamond");
	inline const TCHAR* DiamondFillPath = TEXT("/Game/Taegeuk/UI/Textures/Extra/T_diamond_fill.T_diamond_fill");
	inline const TCHAR* HeroPath = TEXT("/Game/Taegeuk/UI/Textures/Extra/T_equip_hero.T_equip_hero");

	inline const FLinearColor Paper(0.945f, 0.918f, 0.859f, 1.f);
	inline const FLinearColor PaperDim(0.72f, 0.69f, 0.63f, 1.f);
	inline const FLinearColor Ink(0.043f, 0.039f, 0.035f, 1.f);
	inline const FLinearColor InkSoft(0.32f, 0.29f, 0.26f, 1.f);
	inline const FLinearColor SealRed(0.42f, 0.045f, 0.035f, 1.f);
	// 장비로 오른 값 · 비교 값 
	inline const FLinearColor RedText(0.55f, 0.08f, 0.05f, 1.f);
	inline const FLinearColor RedLight(0.95f, 0.45f, 0.38f, 1.f);

	/** 글자 한 단계 (11/16 QA 4단계 「UI 작게」, 전체 배율 대신): 18~48pt 글자만 줄임.
	 *  작은 글자(퀘스트 진행 · 키 안내 등)는 읽기 위해, 큰 제목(메뉴 제목 · 사망 · 클리어)은 모양 때문에 그대로 */
	constexpr float TextStep = 0.88f;
	inline int32 UISize(int32 Size)
	{
		return (Size < 18 || Size > 48) ? Size : FMath::RoundToInt(Size * TextStep);
	}

	/** 글씨의 글꼴만 바꿈 (크기 · 색은 그대로). 글꼴 자산이 없으면 그대로 둠 */
	inline void UseFont(UTextBlock* Block, const TCHAR* Path)
	{
		if (UFont* Font = LoadObject<UFont>(nullptr, Path))
		{
			FSlateFontInfo Info = Block->GetFont();
			Info.FontObject = Font;
			Info.TypefaceFontName = NAME_None;
			Block->SetFont(Info);
		}
	}

	inline UTexture2D* Texture(const TCHAR* Path)
	{
		return LoadObject<UTexture2D>(nullptr, Path);
	}

	/** 글씨 (bTitle = 송명체, 아니면 고운바탕) */
	inline UTextBlock* Text(UWidgetTree* Tree, int32 Size, const FLinearColor& Color, const FText& InText, bool bTitle = false, ETextJustify::Type Justify = ETextJustify::Left)
	{
		UTextBlock* Block = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Block->SetFont(FSlateFontInfo(LoadObject<UFont>(nullptr, bTitle ? TitleFontPath : BodyFontPath), UISize(Size)));
		Block->SetColorAndOpacity(FSlateColor(Color));
		Block->SetJustification(Justify);
		Block->SetText(InText);
		return Block;
	}

	/**
	 * 그림 크기 */
	inline void SetImageSize(UImage* Picture, const FVector2D& Size)
	{
		FSlateBrush Brush = Picture->GetBrush();
		Brush.ImageSize = Size;
		Picture->SetBrush(Brush);
	}

	/** 그림 한 장 (Size가 0이면 그림 원래 크기) */
	inline UImage* Image(UWidgetTree* Tree, const TCHAR* Path, const FLinearColor& Tint = FLinearColor::White, FVector2D Size = FVector2D::ZeroVector)
	{
		UImage* Picture = Tree->ConstructWidget<UImage>(UImage::StaticClass());
		if (UTexture2D* Tex = Texture(Path))
		{
			Picture->SetBrushFromTexture(Tex, Size.IsZero());
		}
		Picture->SetColorAndOpacity(Tint);
		if (!Size.IsZero())
		{
			SetImageSize(Picture, Size);
		}
		return Picture;
	}

	/**
	 * 늘려도 가장자리가 그대로인 틀 (9칸 나눔)
	 * Margin은 그림 크기에 대한 비율, 가장자리는 그림 원래 크기 x Scale로 그림 (선 굵기가 원본과 같게)
	 */
	inline FSlateBrush BoxBrush(const TCHAR* Path, const FMargin& Margin, const FLinearColor& Tint = FLinearColor::White, float Scale = 1.f)
	{
		FSlateBrush Brush;
		UTexture2D* Tex = Texture(Path);
		Brush.SetResourceObject(Tex);
		Brush.DrawAs = ESlateBrushDrawType::Box;
		Brush.Margin = Margin;
		Brush.TintColor = FSlateColor(Tint);
		if (Tex)
		{
			Brush.ImageSize = FVector2D(Tex->GetSizeX(), Tex->GetSizeY()) * Scale;
		}
		return Brush;
	}

	// 소재별 틀 (가장자리 비율은 원본 그림의 선 위치에 맞춤)
	inline const TCHAR* PaperDarkPath = TEXT("/Game/Taegeuk/UI/Textures/Frames/T_panel_paper_dark.T_panel_paper_dark");

	inline FSlateBrush PaperBrush()
	{
		return BoxBrush(PaperPath, FMargin(0.05f));
	}

	inline FSlateBrush LineBrush(float Scale = 1.f)
	{
		return BoxBrush(LinePath, FMargin(0.06f, 0.2f), FLinearColor::White, Scale);
	}

	inline FSlateBrush DarkBrush(float Scale = 1.f)
	{
		return BoxBrush(PaperDarkPath, FMargin(0.05f), FLinearColor::White, Scale);
	}

	inline FSlateBrush TagInkBrush(float Scale = 1.f)
	{
		return BoxBrush(TagInkPath, FMargin(0.15f, 0.25f), FLinearColor::White, Scale);
	}

	inline FSlateBrush InkButtonBrush(float Scale = 1.f)
	{
		return BoxBrush(InkButtonPath, FMargin(0.1f, 0.25f), FLinearColor::White, Scale);
	}

	inline FSlateBrush KeycapBrush(bool bDark, float Scale = 0.3f)
	{
		return BoxBrush(bDark ? KeycapDarkPath : KeycapPath, FMargin(0.25f), FLinearColor::White, Scale);
	}

	/**
	 * 둥근 알약 표시
	 * 그림 틀을 작게 줄이면 선이 뭉개져 글과 겹쳐서 둥근 상자 브러시로 그림
	 */
	inline FSlateBrush PillBrush(bool bFilled)
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
		Brush.TintColor = FSlateColor(bFilled ? Ink : FLinearColor(0.f, 0.f, 0.f, 0.f));
		Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::HalfHeightRadius;
		Brush.OutlineSettings.Color = FSlateColor(Ink);
		Brush.OutlineSettings.Width = 1.5f;
		return Brush;
	}

	/**
	 * 얇은 먹 선 테두리 (탭처럼 작은 칸)
	 * 선 그림 틀(T_button_line)은 작게 줄이면 선이 안쪽으로 들어와 글과 겹쳐 괄호처럼 보여서 상자 브러시로 그림
	 */
	inline FSlateBrush OutlineBrush(float Radius = 3.f, float Width = 1.5f)
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
		Brush.TintColor = FSlateColor(FLinearColor(0.f, 0.f, 0.f, 0.f));
		Brush.OutlineSettings = FSlateBrushOutlineSettings(FVector4(Radius, Radius, Radius, Radius), FSlateColor(Ink), Width);
		return Brush;
	}

	/** 단색 판 (먹 판처럼 테두리 그림 없이) */
	inline FSlateBrush SolidBrush(const FLinearColor& Color)
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::Box;
		Brush.TintColor = FSlateColor(Color);
		return Brush;
	}

	/** 버튼 안을 꽉 채우는 내용 (버튼 슬롯 기본은 가운데 정렬이라 틀이 글자 크기로 줄어듦) */
	inline void ButtonContent(UButton* Button, UWidget* Content)
	{
		if (UButtonSlot* ContentSlot = Cast<UButtonSlot>(Button->SetContent(Content)))
		{
			ContentSlot->SetHorizontalAlignment(HAlign_Fill);
			ContentSlot->SetVerticalAlignment(VAlign_Fill);
			ContentSlot->SetPadding(FMargin(0.f));
		}
	}

	/** 버튼 바탕은 그리지 않음 (내용의 틀로 모양을 냄) */
	inline FButtonStyle ClearButtonStyle(FButtonStyle Style)
	{
		for (FSlateBrush* Brush : { &Style.Normal, &Style.Hovered, &Style.Pressed, &Style.Disabled })
		{
			Brush->DrawAs = ESlateBrushDrawType::NoDrawType;
		}
		Style.NormalPadding = FMargin(0.f);
		Style.PressedPadding = FMargin(0.f);
		return Style;
	}

	/** 그림 틀 (내용 둘레에 그림을 늘려 깔기) */
	inline UBorder* Frame(UWidgetTree* Tree, const FSlateBrush& Brush, const FMargin& Padding)
	{
		UBorder* Border = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Border->SetBrush(Brush);
		Border->SetPadding(Padding);
		return Border;
	}

	/** 캔버스 위 자리 (기준점은 왼쪽 위) */
	inline UCanvasPanelSlot* Place(UCanvasPanel* Canvas, UWidget* Widget, const FVector2D& Position, const FVector2D& Size, const FVector2D& Alignment = FVector2D::ZeroVector)
	{
		UCanvasPanelSlot* Slot = Canvas->AddChildToCanvas(Widget);
		Slot->SetAnchors(FAnchors(0.f, 0.f));
		Slot->SetAlignment(Alignment);
		Slot->SetPosition(Position);
		Slot->SetSize(Size);
		return Slot;
	}

	/** 캔버스 위 자리 (크기는 내용에 맞춤) */
	inline UCanvasPanelSlot* PlaceAuto(UCanvasPanel* Canvas, UWidget* Widget, const FVector2D& Position, const FVector2D& Alignment = FVector2D::ZeroVector)
	{
		UCanvasPanelSlot* Slot = Place(Canvas, Widget, Position, FVector2D::ZeroVector, Alignment);
		Slot->SetAutoSize(true);
		return Slot;
	}

	/** 아이템 아이콘 자리: 어두운 원 바탕, 아이콘(처음엔 숨김), 금빛 고리 순서로 겹침 */
	inline UOverlay* RingIcon(UWidgetTree* Tree, float Size, UImage*& OutIcon)
	{
		UOverlay* Ring = Tree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
		auto AddCentered = [Ring](UWidget* Child)
		{
			UOverlaySlot* ChildSlot = Ring->AddChildToOverlay(Child);
			ChildSlot->SetHorizontalAlignment(HAlign_Center);
			ChildSlot->SetVerticalAlignment(VAlign_Center);
		};
		AddCentered(Image(Tree, DotPath, FLinearColor(0.09f, 0.08f, 0.07f, 1.f), FVector2D(Size * 0.86f, Size * 0.86f)));
		OutIcon = Tree->ConstructWidget<UImage>(UImage::StaticClass());
		SetImageSize(OutIcon, FVector2D(Size * 0.7f, Size * 0.7f));
		OutIcon->SetVisibility(ESlateVisibility::Hidden);
		AddCentered(OutIcon);
		AddCentered(Image(Tree, RingSlotPath, FLinearColor::White, FVector2D(Size, Size)));
		return Ring;
	}

	/** 아이템 아이콘을 넣거나 비움 (크기는 만들 때 정한 브러시 크기 그대로) */
	inline void SetIcon(UImage* Icon, const TSoftObjectPtr<UTexture2D>& Icon2D)
	{
		if (!Icon)
		{
			return;
		}
		UTexture2D* Loaded = Icon2D.LoadSynchronous();
		Icon->SetBrushFromTexture(Loaded);
		Icon->SetVisibility(Loaded ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}

	/** 부모 전체에 채우기 */
	inline void Fill(UCanvasPanel* Canvas, UWidget* Widget)
	{
		UCanvasPanelSlot* Slot = Canvas->AddChildToCanvas(Widget);
		Slot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		Slot->SetOffsets(FMargin(0.f));
	}
}
