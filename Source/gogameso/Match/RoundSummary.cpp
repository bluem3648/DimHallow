#include "Match/RoundSummary.h"
#include "HAL/PlatformTime.h"

void URoundSummarySubsystem::SetPending(const FRoundSummary& Summary)
{
	Pending = Summary;
	bHasPending = true;
	ReceivedAt = FPlatformTime::Seconds();
}

bool URoundSummarySubsystem::TakePending(FRoundSummary& OutSummary)
{
	if (!bHasPending) return false;
	bHasPending = false;
	// 오래전에 받은 결과는 이번 로비 복귀와 상관없으므로 버립니다.
	if (FPlatformTime::Seconds() - ReceivedAt > MaxPendingAge) return false;
	OutSummary = Pending;
	return true;
}
