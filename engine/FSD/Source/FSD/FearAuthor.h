// Declare the editor commandlet and the stock types resolved by Shipping.
#pragma once

#include "Commandlets/Commandlet.h"
#include "Components/ActorComponent.h"
#include "Engine/DataAsset.h"
#include "Engine/Texture2D.h"
#include "GameFramework/Pawn.h"
#include "FearAuthor.generated.h"

UCLASS(BlueprintType)
class AFSDPawn : public APawn
{
    GENERATED_BODY()

public:
    // Native flag set by fear sources. The AI's blackboard owns the flee branch.
    UPROPERTY(BlueprintReadOnly, Transient)
    bool IsFleeing = false;
};

UCLASS(Abstract, BlueprintType)
class UDeepPathfinderMovement : public UActorComponent
{
    GENERATED_BODY()
};

UCLASS(Abstract, BlueprintType)
class UHealthComponentBase : public UActorComponent
{
    GENERATED_BODY()

public:
    // Use the game's alive check before creating a status marker.
    UFUNCTION(BlueprintPure)
    bool IsAlive() const { return true; }
};

UCLASS(Abstract, BlueprintType)
class UEnemyHealthComponent : public UHealthComponentBase
{
    GENERATED_BODY()
};

UCLASS(BlueprintType)
class UPawnAffliction : public UDataAsset
{
    GENERATED_BODY()

public:
    // The stock enemy status widget draws this glyph and tint.
    UPROPERTY(EditAnywhere)
    UTexture2D* Icon = nullptr;

    // Serialize the authored white tint even when the Shipping default differs.
    UPROPERTY(EditAnywhere)
    FColor IconColor = FColor::Black;

    // The stock UI applies this color to the hexagonal background.
    UPROPERTY(EditAnywhere)
    FColor IconColorBG = FColor::Black;
};

UCLASS(BlueprintType)
class UPawnAfflictionComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    // Check the mod's own active status before adding or removing it.
    UFUNCTION(BlueprintPure)
    bool IsAfflictedBy(UPawnAffliction* Affliction) const { return false; }

    // Use the stock networked affliction path.
    UFUNCTION(BlueprintCallable)
    void PushAffliction(UPawnAffliction* Affliction, bool Networked) {}

    // Remove the same stock affliction instance on authoritative recovery.
    UFUNCTION(BlueprintCallable)
    void PopAffliction(UPawnAffliction* Affliction) {}
};

UCLASS()
class UFearAuthorCommandlet : public UCommandlet
{
    GENERATED_BODY()

public:
    // Author the two owned assets or filter their cooked registry.
    virtual int32 Main(const FString& Params) override;
};
