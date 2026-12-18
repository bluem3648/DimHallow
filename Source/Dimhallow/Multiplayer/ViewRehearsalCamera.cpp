#include "Multiplayer/ViewRehearsalCamera.h"
#include "Camera/CameraTypes.h"

bool UViewRehearsalCamera::ModifyCamera(float DeltaTime, FMinimalViewInfo& InOutPOV)
{
	InOutPOV.Location = Location;
	InOutPOV.Rotation = Rotation;
	// 가까운 것부터 먼 것까지 넓게 담아야 적은 장면으로 다 그려 둘 수 있습니다
	InOutPOV.FOV = 100.0f;
	// 다른 흔들림 효과는 얹지 않습니다
	return true;
}
