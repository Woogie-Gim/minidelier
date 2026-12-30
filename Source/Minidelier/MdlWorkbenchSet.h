#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MdlWorkbenchSet.generated.h"

/** 작업대 상판과 조명 */
UCLASS()
class AMdlWorkbenchSet : public AActor
{
	GENERATED_BODY()

public:
	AMdlWorkbenchSet();

	virtual void BeginPlay() override;

private:
	UPROPERTY()
	TObjectPtr<class UStaticMeshComponent> Table;
};
