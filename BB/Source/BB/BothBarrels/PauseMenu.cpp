// Both Barrels

#include "PauseMenu.h"
#include "BBGameUserSettings.h"
#include "RecoilCharacter.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Framework/Application/SlateApplication.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"

namespace MenuLook
{
	// the colours of the drawn HUD: bone paper, shell-hull red, marker ink
	const FLinearColor Bone = FLinearColor::FromSRGBColor(FColor(237, 222, 194));
	const FLinearColor Blood = FLinearColor::FromSRGBColor(FColor(214, 44, 34));
	const FLinearColor Ink = FLinearColor::FromSRGBColor(FColor(20, 16, 14));

	/** The width of the setting names, so the sliders line up */
	constexpr float LabelWidth = 290.0f;
	constexpr float ValueWidth = 110.0f;
	constexpr float MarkerSize = 60.0f;

	/** Frame I of a boil, or null if there are no frames */
	UTexture2D* Frame(const TArray<TObjectPtr<UTexture2D>>& Frames, int32 I)
	{
		return Frames.Num() > 0 ? Frames[I % Frames.Num()].Get() : nullptr;
	}

	/** Frame rate limits the choice goes through, 0 = no limit */
	constexpr float FrameLimits[] = { 30.0f, 60.0f, 120.0f, 144.0f, 240.0f, 0.0f };
}

void UPauseMenu::Open(ARecoilCharacter* InPlayer, const FMenuArt& InArt)
{
	Player = InPlayer;
	Art = InArt;

	// the tree is built here, before the widget is shown for the first time
	Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;

	UImage* Veil = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Veil"));
	Veil->SetColorAndOpacity(FLinearColor(0.02f, 0.0f, 0.004f, 0.8f));

	UCanvasPanelSlot* VeilSlot = Root->AddChildToCanvas(Veil);
	VeilSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
	VeilSlot->SetOffsets(FMargin(0.0f));

	// both pages are columns in the middle of the screen, only one is visible
	for (int32 Page = 0; Page < 2; ++Page)
	{
		UVerticalBox* PageBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());

		UCanvasPanelSlot* PageSlot = Root->AddChildToCanvas(PageBox);
		PageSlot->SetAnchors(FAnchors(0.5f, 0.5f));
		PageSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		PageSlot->SetAutoSize(true);

		Pages.Add(PageBox);
	}

	// the pause page
	UTextBlock* Title = MakeText(NSLOCTEXT("PauseMenu", "Paused", "Paused"), true, 120.0f, MenuLook::Blood);
	Pages[0]->AddChildToVerticalBox(Title)->SetHorizontalAlignment(HAlign_Center);
	Pages[0]->AddChildToVerticalBox(WidgetTree->ConstructWidget<USpacer>())->SetPadding(FMargin(0.0f, 20.0f));

	AddButton(Pages[0], 0, NSLOCTEXT("PauseMenu", "Resume", "Resume"), 64.0f, EMenuAction::Resume);
	AddButton(Pages[0], 0, NSLOCTEXT("PauseMenu", "Settings", "Settings"), 64.0f, EMenuAction::OpenSettings);
	AddButton(Pages[0], 0, NSLOCTEXT("PauseMenu", "Quit", "Quit"), 64.0f, EMenuAction::Quit);

	// the settings page
	UTextBlock* SettingsTitle = MakeText(NSLOCTEXT("PauseMenu", "Settings", "Settings"), true, 84.0f, MenuLook::Blood);
	Pages[1]->AddChildToVerticalBox(SettingsTitle)->SetHorizontalAlignment(HAlign_Center);

	// two columns: sound and mouse on the left, the picture on the right, so the page fits a wide screen
	UHorizontalBox* Columns = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Pages[1]->AddChildToVerticalBox(Columns)->SetHorizontalAlignment(HAlign_Center);

	UVerticalBox* Left = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	UVerticalBox* Right = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Columns->AddChildToHorizontalBox(Left);
	Columns->AddChildToHorizontalBox(WidgetTree->ConstructWidget<USpacer>())->SetPadding(FMargin(40.0f, 0.0f));
	Columns->AddChildToHorizontalBox(Right);

	AddSection(Left, NSLOCTEXT("PauseMenu", "Sound", "Sound"));
	AddSetting(Left, NSLOCTEXT("PauseMenu", "Master", "Master volume"), EMenuAction::Slider, EMenuSetting::MasterVolume);
	AddSetting(Left, NSLOCTEXT("PauseMenu", "Music", "Music"), EMenuAction::Slider, EMenuSetting::MusicVolume);
	AddSetting(Left, NSLOCTEXT("PauseMenu", "Effects", "Effects"), EMenuAction::Slider, EMenuSetting::EffectsVolume);

	AddSection(Left, NSLOCTEXT("PauseMenu", "Mouse", "Mouse"));
	AddSetting(Left, NSLOCTEXT("PauseMenu", "Sensitivity", "Sensitivity"), EMenuAction::Slider, EMenuSetting::MouseSensitivity, 0.2f, 3.0f, 0.1f);
	AddSetting(Left, NSLOCTEXT("PauseMenu", "InvertY", "Invert Y"), EMenuAction::Switch, EMenuSetting::InvertMouseY);

	AddSection(Right, NSLOCTEXT("PauseMenu", "Picture", "Picture"));
	AddSetting(Right, NSLOCTEXT("PauseMenu", "FOV", "Field of view"), EMenuAction::Slider, EMenuSetting::FieldOfView, 70.0f, 110.0f, 1.0f);
	AddSetting(Right, NSLOCTEXT("PauseMenu", "Quality", "Quality"), EMenuAction::Choice, EMenuSetting::Quality, 0.0f, 1.0f, 1.0f,
		{ NSLOCTEXT("PauseMenu", "Low", "Low"), NSLOCTEXT("PauseMenu", "Medium", "Medium"), NSLOCTEXT("PauseMenu", "High", "High"), NSLOCTEXT("PauseMenu", "Epic", "Epic") });
	AddSetting(Right, NSLOCTEXT("PauseMenu", "Window", "Window"), EMenuAction::Choice, EMenuSetting::WindowMode, 0.0f, 1.0f, 1.0f,
		{ NSLOCTEXT("PauseMenu", "Windowed", "Windowed"), NSLOCTEXT("PauseMenu", "Borderless", "Borderless"), NSLOCTEXT("PauseMenu", "Fullscreen", "Fullscreen") });
	AddSetting(Right, NSLOCTEXT("PauseMenu", "VSync", "VSync"), EMenuAction::Switch, EMenuSetting::VSync);
	AddSetting(Right, NSLOCTEXT("PauseMenu", "FrameLimit", "Frame limit"), EMenuAction::Choice, EMenuSetting::FrameLimit, 0.0f, 1.0f, 1.0f,
		{ FText::FromString(TEXT("30")), FText::FromString(TEXT("60")), FText::FromString(TEXT("120")), FText::FromString(TEXT("144")), FText::FromString(TEXT("240")), NSLOCTEXT("PauseMenu", "NoLimit", "None") });

	Pages[1]->AddChildToVerticalBox(WidgetTree->ConstructWidget<USpacer>())->SetPadding(FMargin(0.0f, 14.0f));
	AddButton(Pages[1], 1, NSLOCTEXT("PauseMenu", "Defaults", "Defaults"), 36.0f, EMenuAction::Defaults);
	AddButton(Pages[1], 1, NSLOCTEXT("PauseMenu", "Back", "Back"), 56.0f, EMenuAction::Back);

	// the crosshair that marks the line under the mouse, on top of everything
	Marker = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("Marker"));
	Marker->SetDesiredSizeOverride(FVector2D(MenuLook::MarkerSize));
	Marker->SetVisibility(ESlateVisibility::HitTestInvisible);
	Marker->SetRenderOpacity(0.0f);
	Root->AddChildToCanvas(Marker)->SetAutoSize(true);

	// keys come to us, not to the game
	SetIsFocusable(true);

	ShowPage(0);
	RefreshAll();
	Boil();

	PlayMenuSound(Art.OpenSound);
}

UTextBlock* UPauseMenu::MakeText(const FText& Text, bool bTitleFont, float Size, const FLinearColor& Color)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Block->SetText(Text);

	if (UFont* Font = bTitleFont ? Art.TitleFont : Art.TextFont)
	{
		// the ink outline is what makes it look drawn over the game, like the crosshair
		FSlateFontInfo Info(Font, Size);
		Info.OutlineSettings.OutlineSize = Size >= 60.0f ? 4 : 2;
		Info.OutlineSettings.OutlineColor = MenuLook::Ink;
		Block->SetFont(Info);
	}

	Block->SetColorAndOpacity(FSlateColor(Color));
	Block->SetShadowOffset(FVector2D(2.0f, 3.0f));
	Block->SetShadowColorAndOpacity(FLinearColor(MenuLook::Ink.R, MenuLook::Ink.G, MenuLook::Ink.B, 0.85f));

	return Block;
}

void UPauseMenu::AddButton(UVerticalBox* PageBox, int32 Page, const FText& Text, float Size, EMenuAction Action)
{
	UTextBlock* Label = MakeText(Text, true, Size, MenuLook::Bone);

	UVerticalBoxSlot* LabelSlot = PageBox->AddChildToVerticalBox(Label);
	LabelSlot->SetHorizontalAlignment(HAlign_Center);
	LabelSlot->SetPadding(FMargin(0.0f, 2.0f));

	FMenuItem& Item = Items.AddDefaulted_GetRef();
	Item.Action = Action;
	Item.Page = Page;
	Item.Hit = Label;
	Item.Label = Label;
}

void UPauseMenu::AddSection(UVerticalBox* PageBox, const FText& Text)
{
	UVerticalBoxSlot* SectionSlot = PageBox->AddChildToVerticalBox(MakeText(Text, true, 40.0f, MenuLook::Blood));
	SectionSlot->SetPadding(FMargin(0.0f, 16.0f, 0.0f, 2.0f));
}

void UPauseMenu::AddSetting(UVerticalBox* PageBox, const FText& Text, EMenuAction Action, EMenuSetting Setting, float Min, float Max, float Step, const TArray<FText>& Options)
{
	// a row: name | control | value
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	PageBox->AddChildToVerticalBox(Row)->SetPadding(FMargin(0.0f, 3.0f));

	UTextBlock* Label = MakeText(Text, false, 26.0f, MenuLook::Bone);
	USizeBox* LabelBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	LabelBox->SetWidthOverride(MenuLook::LabelWidth);
	LabelBox->AddChild(Label);
	Row->AddChildToHorizontalBox(LabelBox)->SetVerticalAlignment(VAlign_Center);

	// the control lives in an overlay of a fixed size, so the handle can be placed along it
	USizeBox* ControlBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	ControlBox->SetWidthOverride(ControlWidth);
	ControlBox->SetHeightOverride(ShellSize.Y + 6.0f);
	Row->AddChildToHorizontalBox(ControlBox)->SetVerticalAlignment(VAlign_Center);

	UOverlay* Control = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
	ControlBox->AddChild(Control);

	FMenuItem& Item = Items.AddDefaulted_GetRef();
	Item.Action = Action;
	Item.Setting = Setting;
	Item.Page = 1;
	Item.Hit = Row;
	Item.Label = Label;
	Item.Min = Min;
	Item.Max = Max;
	Item.Step = Step;
	Item.Options = Options;

	if (Action == EMenuAction::Slider || Action == EMenuAction::Switch)
	{
		if (Action == EMenuAction::Slider)
		{
			// a chalk line, the shell slides along it
			UImage* Line = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
			Line->SetDesiredSizeOverride(FVector2D(ControlWidth, 24.0f));
			UOverlaySlot* LineSlot = Control->AddChildToOverlay(Line);
			LineSlot->SetHorizontalAlignment(HAlign_Fill);
			LineSlot->SetVerticalAlignment(VAlign_Center);
			Lines.Add(Line);
		}

		UImage* Shell = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Shell->SetDesiredSizeOverride(ShellSize);
		UOverlaySlot* ShellSlot = Control->AddChildToOverlay(Shell);
		ShellSlot->SetHorizontalAlignment(HAlign_Left);
		ShellSlot->SetVerticalAlignment(VAlign_Center);
		Item.Shell = Shell;

		// the number, or on / off
		UTextBlock* Value = MakeText(FText::GetEmpty(), false, 26.0f, MenuLook::Bone);
		USizeBox* ValueBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		ValueBox->SetWidthOverride(MenuLook::ValueWidth);
		ValueBox->AddChild(Value);
		Value->SetJustification(ETextJustify::Right);
		Row->AddChildToHorizontalBox(ValueBox)->SetVerticalAlignment(VAlign_Center);
		Item.Value = Value;
	}
	else
	{
		// a choice: the option between two arrows, in the middle of the control
		UTextBlock* Value = MakeText(FText::GetEmpty(), false, 26.0f, MenuLook::Bone);
		UOverlaySlot* ValueSlot = Control->AddChildToOverlay(Value);
		ValueSlot->SetHorizontalAlignment(HAlign_Center);
		ValueSlot->SetVerticalAlignment(VAlign_Center);
		Item.Value = Value;

		// empty value column, so the rows keep one width
		USizeBox* ValueBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		ValueBox->SetWidthOverride(MenuLook::ValueWidth);
		Row->AddChildToHorizontalBox(ValueBox);
	}
}

void UPauseMenu::ShowPage(int32 Page)
{
	// leaving the settings: write them to disk once, not on every slider step
	if (ShownPage == 1 && Page != 1 && bDirty)
	{
		if (UBBGameUserSettings* Settings = UBBGameUserSettings::Get())
		{
			Settings->SaveSettings();
		}

		bDirty = false;
	}

	ShownPage = Page;
	Hovered = INDEX_NONE;
	Dragging = INDEX_NONE;

	for (int32 Index = 0; Index < Pages.Num(); ++Index)
	{
		Pages[Index]->SetVisibility(Index == Page ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
}

void UPauseMenu::GoBack()
{
	if (ShownPage == 1)
	{
		PlayMenuSound(Art.ClickSound);
		ShowPage(0);
		return;
	}

	if (ARecoilCharacter* Owner = Player.Get())
	{
		PlayMenuSound(Art.CloseSound);
		Owner->ClosePauseMenu();
	}
}

int32 UPauseMenu::ItemUnderCursor(const FVector2D& ScreenPosition) const
{
	for (int32 Index = 0; Index < Items.Num(); ++Index)
	{
		const FMenuItem& Item = Items[Index];

		if (Item.Page == ShownPage && Item.Hit && Item.Hit->GetCachedGeometry().IsUnderLocation(ScreenPosition))
		{
			return Index;
		}
	}

	return INDEX_NONE;
}

FReply UPauseMenu::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	const FVector2D Position = InMouseEvent.GetScreenSpacePosition();
	const int32 Index = ItemUnderCursor(Position);

	if (Index == INDEX_NONE)
	{
		return FReply::Handled();
	}

	const FMenuItem& Item = Items[Index];
	const bool bRight = InMouseEvent.GetEffectingButton() == EKeys::RightMouseButton;

	if (Item.Action == EMenuAction::Slider)
	{
		// only the control part of the row grabs the shell, the name doesn't
		const FGeometry& Track = Item.Shell->GetParent()->GetCachedGeometry();

		if (!Track.IsUnderLocation(Position))
		{
			return FReply::Handled();
		}

		Dragging = Index;
		DragSlider(Index, Position);
		return FReply::Handled().CaptureMouse(TakeWidget());
	}

	int32 Direction = bRight ? -1 : 1;

	// a choice: the left part of it is the left arrow
	if (Item.Action == EMenuAction::Choice && !bRight)
	{
		const FGeometry& ValueGeometry = Item.Value->GetCachedGeometry();
		const FVector2D Local = ValueGeometry.AbsoluteToLocal(Position);

		if (Local.X < ValueGeometry.GetLocalSize().X / 3.0f)
		{
			Direction = -1;
		}
	}

	Activate(Index, Direction);
	return FReply::Handled();
}

FReply UPauseMenu::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (Dragging != INDEX_NONE)
	{
		DragSlider(Dragging, InMouseEvent.GetScreenSpacePosition());
		return FReply::Handled();
	}

	return Super::NativeOnMouseMove(InGeometry, InMouseEvent);
}

FReply UPauseMenu::NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (Dragging != INDEX_NONE)
	{
		// a click at the level you just set, so you hear it
		const EMenuSetting Setting = Items[Dragging].Setting;
		const bool bSound = Setting == EMenuSetting::MasterVolume || Setting == EMenuSetting::EffectsVolume;
		PlayMenuSound(Art.ClickSound, bSound ? 1.0f : 0.6f);

		Dragging = INDEX_NONE;
		return FReply::Handled().ReleaseMouseCapture();
	}

	return Super::NativeOnMouseButtonUp(InGeometry, InMouseEvent);
}

FReply UPauseMenu::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	// Esc in a built game; in the editor Esc stops the play session, so P does the same
	if (InKeyEvent.GetKey() == EKeys::Escape || InKeyEvent.GetKey() == EKeys::P)
	{
		GoBack();
		return FReply::Handled();
	}

	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UPauseMenu::DragSlider(int32 ItemIndex, const FVector2D& ScreenPosition)
{
	const FMenuItem& Item = Items[ItemIndex];
	const FGeometry& Track = Item.Shell->GetParent()->GetCachedGeometry();

	// where along the line the cursor is, the shell's middle follows it
	const float Width = Track.GetLocalSize().X;
	const float X = Track.AbsoluteToLocal(ScreenPosition).X;
	const float Alpha = FMath::Clamp((X - ShellSize.X * 0.5f) / FMath::Max(Width - ShellSize.X, 1.0f), 0.0f, 1.0f);

	float Value = Item.Min + Alpha * (Item.Max - Item.Min);
	Value = Item.Min + FMath::RoundToFloat((Value - Item.Min) / Item.Step) * Item.Step;

	SetSetting(Item.Setting, FMath::Clamp(Value, Item.Min, Item.Max));
	RefreshItem(ItemIndex);
}

void UPauseMenu::Activate(int32 ItemIndex, int32 Direction)
{
	FMenuItem& Item = Items[ItemIndex];

	switch (Item.Action)
	{
	case EMenuAction::Resume:
		GoBack();
		break;

	case EMenuAction::OpenSettings:
		PlayMenuSound(Art.ClickSound);
		ShowPage(1);
		break;

	case EMenuAction::Back:
		GoBack();
		break;

	case EMenuAction::Quit:
		PlayMenuSound(Art.CloseSound);
		UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
		break;

	case EMenuAction::Defaults:
		if (UBBGameUserSettings* Settings = UBBGameUserSettings::Get())
		{
			Settings->SetToDefaults();
			Settings->ApplySettings(false);

			if (ARecoilCharacter* Owner = Player.Get())
			{
				Owner->ApplyPlayerSettings();
			}

			bDirty = true;
			RefreshAll();
			PlayMenuSound(Art.ClickSound);
		}
		break;

	case EMenuAction::Switch:
	{
		const bool bOn = GetSetting(Item.Setting) < 0.5f;
		SetSetting(Item.Setting, bOn ? 1.0f : 0.0f);
		RefreshItem(ItemIndex);
		PlayMenuSound(bOn ? Art.ClickSound : Art.OffSound);
		break;
	}

	case EMenuAction::Choice:
	{
		// round and round through the options; a custom quality (-1) steps onto the first or the last
		const int32 Count = Item.Options.Num();
		int32 Option = FMath::RoundToInt(GetSetting(Item.Setting));
		Option = Option < 0 ? (Direction > 0 ? 0 : Count - 1) : (Option + Direction + Count) % Count;

		SetSetting(Item.Setting, Option);
		RefreshItem(ItemIndex);
		PlayMenuSound(Art.ClickSound);
		break;
	}

	default:
		break;
	}
}

float UPauseMenu::GetSetting(EMenuSetting Setting) const
{
	const UBBGameUserSettings* Settings = UBBGameUserSettings::Get();

	if (!Settings)
	{
		return 0.0f;
	}

	switch (Setting)
	{
	case EMenuSetting::MasterVolume:		return Settings->MasterVolume;
	case EMenuSetting::MusicVolume:			return Settings->MusicVolume;
	case EMenuSetting::EffectsVolume:		return Settings->EffectsVolume;
	case EMenuSetting::MouseSensitivity:	return Settings->MouseSensitivity;
	case EMenuSetting::InvertMouseY:		return Settings->bInvertMouseY ? 1.0f : 0.0f;
	case EMenuSetting::FieldOfView:			return Settings->FieldOfView;
	case EMenuSetting::Quality:				return Settings->GetOverallScalabilityLevel();
	case EMenuSetting::VSync:				return Settings->IsVSyncEnabled() ? 1.0f : 0.0f;

	// the options go Windowed, Borderless, Fullscreen; the engine counts the other way
	case EMenuSetting::WindowMode:			return 2 - static_cast<int32>(Settings->GetFullscreenMode());

	case EMenuSetting::FrameLimit:
	{
		// the closest option to whatever is set
		const float Limit = Settings->GetFrameRateLimit();
		int32 Best = UE_ARRAY_COUNT(MenuLook::FrameLimits) - 1;

		for (int32 Index = 0; Index < UE_ARRAY_COUNT(MenuLook::FrameLimits); ++Index)
		{
			if (FMath::IsNearlyEqual(MenuLook::FrameLimits[Index], Limit, 1.0f))
			{
				Best = Index;
			}
		}

		return Best;
	}

	default:
		return 0.0f;
	}
}

void UPauseMenu::SetSetting(EMenuSetting Setting, float Value)
{
	UBBGameUserSettings* Settings = UBBGameUserSettings::Get();

	if (!Settings)
	{
		return;
	}

	bDirty = true;

	switch (Setting)
	{
	case EMenuSetting::MasterVolume:		Settings->MasterVolume = Value; break;
	case EMenuSetting::MusicVolume:			Settings->MusicVolume = Value; break;
	case EMenuSetting::EffectsVolume:		Settings->EffectsVolume = Value; break;
	case EMenuSetting::MouseSensitivity:	Settings->MouseSensitivity = Value; break;
	case EMenuSetting::InvertMouseY:		Settings->bInvertMouseY = Value > 0.5f; break;
	case EMenuSetting::FieldOfView:			Settings->FieldOfView = Value; break;

	// the picture settings belong to the engine: set, then apply
	case EMenuSetting::Quality:
		Settings->SetOverallScalabilityLevel(FMath::RoundToInt(Value));
		Settings->ApplySettings(false);
		break;

	case EMenuSetting::VSync:
		Settings->SetVSyncEnabled(Value > 0.5f);
		Settings->ApplySettings(false);
		break;

	case EMenuSetting::FrameLimit:
		Settings->SetFrameRateLimit(MenuLook::FrameLimits[FMath::Clamp(FMath::RoundToInt(Value), 0, UE_ARRAY_COUNT(MenuLook::FrameLimits) - 1)]);
		Settings->ApplySettings(false);
		break;

	case EMenuSetting::WindowMode:
	{
		const EWindowMode::Type Mode = static_cast<EWindowMode::Type>(2 - FMath::RoundToInt(Value));
		const FIntPoint Desktop = Settings->GetDesktopResolution();

		// full screen takes the monitor's size; a window that big would hang off the screen, so it gets smaller
		if (Mode != EWindowMode::Windowed)
		{
			Settings->SetScreenResolution(Desktop);
		}
		else if (Settings->GetScreenResolution().X >= Desktop.X)
		{
			Settings->SetScreenResolution(FIntPoint(Desktop.X * 3 / 4, Desktop.Y * 3 / 4));
		}

		Settings->SetFullscreenMode(Mode);
		Settings->ApplySettings(false);
		break;
	}

	default:
		break;
	}

	// volumes, mouse and field of view are ours: the player puts them into the game
	if (ARecoilCharacter* Owner = Player.Get())
	{
		Owner->ApplyPlayerSettings();
	}
}

void UPauseMenu::RefreshAll()
{
	for (int32 Index = 0; Index < Items.Num(); ++Index)
	{
		RefreshItem(Index);
	}
}

void UPauseMenu::RefreshItem(int32 ItemIndex)
{
	FMenuItem& Item = Items[ItemIndex];
	const float Value = GetSetting(Item.Setting);

	switch (Item.Action)
	{
	case EMenuAction::Slider:
	{
		// the shell sits along the line at the value
		const float Alpha = FMath::Clamp((Value - Item.Min) / (Item.Max - Item.Min), 0.0f, 1.0f);

		if (UOverlaySlot* ShellSlot = Cast<UOverlaySlot>(Item.Shell->Slot))
		{
			ShellSlot->SetPadding(FMargin(Alpha * (ControlWidth - ShellSize.X), 0.0f, 0.0f, 0.0f));
		}

		FString Text;

		switch (Item.Setting)
		{
		case EMenuSetting::MouseSensitivity:	Text = FString::Printf(TEXT("%.1fx"), Value); break;
		case EMenuSetting::FieldOfView:			Text = FString::Printf(TEXT("%d\u00B0"), FMath::RoundToInt(Value)); break;
		default:								Text = FString::Printf(TEXT("%d%%"), FMath::RoundToInt(Value * 100.0f)); break;
		}

		Item.Value->SetText(FText::FromString(Text));
		break;
	}

	case EMenuAction::Switch:
	{
		// a loaded shell is on, a spent one is off
		const bool bOn = Value > 0.5f;
		Item.Shell->SetBrushFromTexture(MenuLook::Frame(bOn ? Art.FullShell : Art.EmptyShell, BoilFrame));
		Item.Value->SetText(bOn ? NSLOCTEXT("PauseMenu", "On", "On") : NSLOCTEXT("PauseMenu", "Off", "Off"));
		break;
	}

	case EMenuAction::Choice:
	{
		const int32 Option = FMath::RoundToInt(Value);
		const FText Name = Item.Options.IsValidIndex(Option) ? Item.Options[Option] : NSLOCTEXT("PauseMenu", "Custom", "Custom");
		Item.Value->SetText(FText::Format(NSLOCTEXT("PauseMenu", "ChoiceFormat", "<   {0}   >"), Name));
		break;
	}

	default:
		break;
	}
}

void UPauseMenu::Boil()
{
	BoilFrame = (BoilFrame + 1) % 3;

	for (int32 Index = 0; Index < Items.Num(); ++Index)
	{
		const FMenuItem& Item = Items[Index];

		if (Item.Action == EMenuAction::Slider)
		{
			Item.Shell->SetBrushFromTexture(MenuLook::Frame(Art.FullShell, BoilFrame));
		}
		else if (Item.Action == EMenuAction::Switch)
		{
			RefreshItem(Index);
		}
	}

	for (UImage* Line : Lines)
	{
		Line->SetBrushFromTexture(MenuLook::Frame(Art.SliderLine, BoilFrame));
	}

	if (Marker)
	{
		Marker->SetBrushFromTexture(MenuLook::Frame(Art.Marker, BoilFrame));
	}
}

void UPauseMenu::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// the game is stopped, but widgets still tick in real time
	BoilTime += InDeltaTime;

	if (BoilTime >= BoilInterval)
	{
		BoilTime = 0.0f;
		Boil();
	}

	// what the mouse is on: a quiet tick when it moves onto something new
	const int32 NowHovered = Dragging != INDEX_NONE ? Dragging : ItemUnderCursor(FSlateApplication::Get().GetCursorPos());

	if (NowHovered != Hovered && NowHovered != INDEX_NONE)
	{
		PlayMenuSound(Art.HoverSound, 0.5f);
	}

	Hovered = NowHovered;

	for (int32 Index = 0; Index < Items.Num(); ++Index)
	{
		if (Items[Index].Label)
		{
			Items[Index].Label->SetColorAndOpacity(FSlateColor(Index == Hovered ? MenuLook::Blood : MenuLook::Bone));
		}
	}

	// the crosshair stands to the left of the hovered name
	if (Hovered == INDEX_NONE)
	{
		Marker->SetRenderOpacity(0.0f);
		return;
	}

	const FGeometry& LabelGeometry = Items[Hovered].Label->GetCachedGeometry();
	const FVector2D TopLeft = MyGeometry.AbsoluteToLocal(LabelGeometry.GetAbsolutePosition());
	const FVector2D Size = LabelGeometry.GetAbsoluteSize() / FMath::Max(MyGeometry.Scale, 0.01f);

	if (UCanvasPanelSlot* MarkerSlot = Cast<UCanvasPanelSlot>(Marker->Slot))
	{
		MarkerSlot->SetPosition(FVector2D(TopLeft.X - MenuLook::MarkerSize - 10.0f, TopLeft.Y + (Size.Y - MenuLook::MarkerSize) * 0.5f));
	}

	Marker->SetRenderOpacity(1.0f);
}

void UPauseMenu::PlayMenuSound(USoundBase* Sound, float Volume) const
{
	if (Sound)
	{
		// a UI sound plays while the game is paused
		UGameplayStatics::PlaySound2D(this, Sound, Volume, 1.0f, 0.0f, nullptr, nullptr, true);
	}
}
