#include "MonsterManager.h"
#include "Dimhallow.h"

UMonsterManager* UMonsterManager::Get()
{
	// cached weakly: whoever runs the round holds it strongly (the encounter director does), so a
	// round never loses it halfway, and the editor still sees a fresh load after the asset is replaced
	static TWeakObjectPtr<UMonsterManager> Cached;
	static double NextAttempt = 0.0;

	if (UMonsterManager* Found = Cached.Get())
	{
		return Found;
	}

	const TSoftObjectPtr<UMonsterManager>& Path = GetDefault<UMonsterManagerSettings>()->Manager;

	// a missing asset would otherwise be looked for on every call, and this is called every cycle
	const double Now = FPlatformTime::Seconds();

	if (!Path.IsNull() && Now >= NextAttempt)
	{
		Cached = Path.LoadSynchronous();

		if (!Cached.IsValid())
		{
			NextAttempt = Now + 5.0;
			UE_LOG(LogDimhallow, Warning, TEXT("[MonsterManager] %s did not load, using the class defaults"), *Path.ToString());
		}
	}

	return Cached.IsValid() ? Cached.Get() : GetMutableDefault<UMonsterManager>();
}
