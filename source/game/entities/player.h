#ifndef __PLAYER_H__
#define __PLAYER_H__

#include "car.h"
#include <game/inputlistener.h>

class CPlayer : public CCar, public CInputListener
{
public:
	CPlayer(CWorld* world, int x, int y, int z);

	static constexpr int TYPE = 1;

	//void OnContactStart(GameUserData* other);

	void CreateBody(b3WorldId worldId);
	void HandleInput();
	void Update();

private:
	bool m_Fly;

	int m_MaxSpeed;
	int m_MaxRetroSpeed;
	int m_MinSpeed;
	int m_MaxTurnSpeed;
	int m_AccGain;
	int m_DecGain;
	int m_BrakeGain;
	int m_TurnGain;
	int m_ReTurnGain;
	int m_Grip;
	int m_CorrectorActivation;
	int m_AntiRevolutionSystem;

	int m_TrackSpeed;
	int m_TrackGrip;

	int m_CurrentSpeed;
	int m_SlideSpeed;
	int m_FallSpeed;
	int m_UpsideDown; // Tick timer that increases when car is flipped
	int m_Corrector; // 0 = off, else upside-down corrector in progres
	bool m_Sliding;
	bool m_BrakesLightOn;
	int m_HealthTexture;
	bool m_TakenDamageUpsideDown;
};

#endif
