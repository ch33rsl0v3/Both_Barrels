// Both Barrels

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "PauseMenu.generated.h"

class ARecoilCharacter;
class UCanvasPanel;
class UFont;
class UImage;
class UOverlaySlot;
class USoundBase;
class UTextBlock;
class UTexture2D;
class UVerticalBox;
class UWidget;

/** What the pause menu is drawn with: our fonts, the hand-drawn shells and crosshair, the gun's own sounds */
USTRUCT(BlueprintType)
struct FMenuArt
{
	GENERATED_BODY()

	/** Big words: the page titles, the section names, the pause buttons */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Menu")
	TObjectPtr<UFont> TitleFont;

	/** Everything else, the marker hand */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Menu")
	TObjectPtr<UFont> TextFont;

	/** Boil frames of a loaded shell: the slider handle and a switch that is on */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Menu")
	TArray<TObjectPtr<UTexture2D>> FullShell;

	/** Boil frames of a spent shell: a switch that is off */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Menu")
	TArray<TObjectPtr<UTexture2D>> EmptyShell;

	/** Boil frames of the crosshair X, it marks the line under the mouse */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Menu")
	TArray<TObjectPtr<UTexture2D>> Marker;

	/** Boil frames of the chalk line a slider runs along */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Menu")
	TArray<TObjectPtr<UTexture2D>> SliderLine;

	/** The gun breaks open when the game stops... */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Menu")
	TObjectPtr<USoundBase> OpenSound;

	/** ...and snaps shut when it goes on */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Menu")
	TObjectPtr<USoundBase> CloseSound;

	/** The mouse moves onto something */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Menu")
	TObjectPtr<USoundBase> HoverSound;

	/** A click, a switch turned on, a slider let go */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Menu")
	TObjectPtr<USoundBase> ClickSound;

	/** A switch turned off */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Menu")
	TObjectPtr<USoundBase> OffSound;
};

/** Which setting a menu line changes */
enum class EMenuSetting : uint8
{
	None,
	MasterVolume,
	MusicVolume,
	EffectsVolume,
	MouseSensitivity,
	InvertMouseY,
	FieldOfView,
	Quality,
	WindowMode,
	VSync,
	FrameLimit,
};

/** What a click on a menu line does */
enum class EMenuAction : uint8
{
	Resume,
	OpenSettings,
	Quit,
	Back,
	Defaults,
	Slider,
	Switch,
	Choice,
};

/** One thing on the menu the mouse can point at */
struct FMenuItem
{
	EMenuAction Action = EMenuAction::Resume;
	EMenuSetting Setting = EMenuSetting::None;

	/** 0 = the pause page, 1 = the settings page */
	int32 Page = 0;

	/** The area that reacts to the mouse */
	TObjectPtr<UWidget> Hit;

	/** Turns red under the mouse */
	TObjectPtr<UTextBlock> Label;

	/** Shows the value: a number, or the picked option between arrows */
	TObjectPtr<UTextBlock> Value;

	/** The shell: a slider handle or a switch */
	TObjectPtr<UImage> Shell;

	/** Sliders: range and step */
	float Min = 0.0f;
	float Max = 1.0f;
	float Step = 0.01f;

	/** Choices: what each option is called */
	TArray<FText> Options;
};

/**
 *  Esc (or P) stops the game: the gun breaks open, the screen darkens, Resume / Settings / Quit.
 *  Settings: sound, mouse, picture. They apply right away and are written to disk when you leave the page.
 *  Built in code like the level up screen, no widget blueprint. There are no UMG buttons or sliders either:
 *  every line is our drawn text and shells, and one table of items says what the mouse can do with each.
 */
UCLASS()
class BB_API UPauseMenu : public UUserWidget
{
	GENERATED_BODY()

public:

	/** Width of a slider or a choice on a 1080p screen */
	UPROPERTY(EditAnywhere, Category="Menu")
	float ControlWidth = 320.0f;

	/** Size of a shell on a slider or a switch */
	UPROPERTY(EditAnywhere, Category="Menu")
	FVector2D ShellSize = FVector2D(24.0f, 48.0f);

	/** Seconds between drawn frames, the same boil as the crosshair */
	UPROPERTY(EditAnywhere, Category="Menu")
	float BoilInterval = 0.15f;

	/** Builds both pages with this art and shows the pause page */
	void Open(ARecoilCharacter* InPlayer, const FMenuArt& InArt);

	/** Esc: from the settings back to the pause page, from the pause page back to the game */
	void GoBack();

protected:

	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

	virtual FReply NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

	virtual FReply NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	/** A text in one of our fonts with an ink outline and a drop shadow */
	UTextBlock* MakeText(const FText& Text, bool bTitleFont, float Size, const FLinearColor& Color);

	/** A big word you can click, centred on its page */
	void AddButton(UVerticalBox* PageBox, int32 Page, const FText& Text, float Size, EMenuAction Action);

	/** A red section name on the settings page */
	void AddSection(UVerticalBox* PageBox, const FText& Text);

	/** A settings line: the name on the left, then a slider, a switch or a choice, then the value */
	void AddSetting(UVerticalBox* PageBox, const FText& Text, EMenuAction Action, EMenuSetting Setting, float Min = 0.0f, float Max = 1.0f, float Step = 0.01f, const TArray<FText>& Options = TArray<FText>());

	/** The item under the cursor on the shown page, or INDEX_NONE */
	int32 ItemUnderCursor(const FVector2D& ScreenPosition) const;

	/** Does what a click on this item does. Direction is +1 for the left button, -1 for the right one or the left arrow of a choice */
	void Activate(int32 ItemIndex, int32 Direction);

	/** Moves a slider to where the cursor is */
	void DragSlider(int32 ItemIndex, const FVector2D& ScreenPosition);

	/** Shows the pause page (0) or the settings page (1) */
	void ShowPage(int32 Page);

	/** Reads a setting as a number: volumes, sensitivity, degrees, 0/1 for switches, the option index for choices */
	float GetSetting(EMenuSetting Setting) const;

	/** Changes a setting and applies it to the game straight away */
	void SetSetting(EMenuSetting Setting, float Value);

	/** Puts every line in step with the settings: handles, switches, numbers, option names */
	void RefreshAll();

	void RefreshItem(int32 ItemIndex);

	/** Swaps every drawn picture to the next boil frame */
	void Boil();

	/** Plays a menu sound, heard while the game is stopped */
	void PlayMenuSound(USoundBase* Sound, float Volume = 1.0f) const;

	TWeakObjectPtr<ARecoilCharacter> Player;

	UPROPERTY(Transient)
	FMenuArt Art;

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> Root;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UVerticalBox>> Pages;

	/** The crosshair next to the line under the mouse */
	UPROPERTY(Transient)
	TObjectPtr<UImage> Marker;

	/** The chalk lines of the sliders, they boil too */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> Lines;

	TArray<FMenuItem> Items;

	int32 ShownPage = 0;

	int32 Hovered = INDEX_NONE;

	/** The slider being dragged, or INDEX_NONE */
	int32 Dragging = INDEX_NONE;

	/** Settings changed since the page opened, so the file gets written when we leave it */
	bool bDirty = false;

	int32 BoilFrame = 0;
	float BoilTime = 0.0f;
};
