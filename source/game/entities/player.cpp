#include "player.h"

#include <fixed.h>
#include <engine/engine.h>
#include <game/mesh/collider.h>
#include <game/mesh/renderer.h>

CPlayer::CPlayer(CWorld* world, int x, int y, int z) : CCar(world, CPlayer::TYPE, x, y, z), CInputListener()
{
	m_pModel = new CMeshRenderer("models/player.obj");
	m_Fly = false;

	m_Offset[1] = -0.0084f * SCALE_VERTICES;

	m_MaxSpeed = itof32(8);
	m_MaxRetroSpeed = divf32(mulf32(m_MaxSpeed, itof32(2)), itof32(3));
	m_MinSpeed = 2;
	m_MaxTurnSpeed = ftof32(5.75f);
	m_AccGain = ftof32(0.02f);
	m_DecGain = ftof32(0.02f);
	m_BrakeGain = ftof32(0.07f);
	m_TurnGain = ftof32(0.15f);
	m_Grip = ftof32(0.3f);
	m_CorrectorActivation = 3*30;
	m_AntiRevolutionSystem = ftof32(0.2f);

	m_CurrentSpeed = 0;
	m_SlideSpeed = 0;
	m_FallSpeed = 0;
	m_UpsideDown = 0;
	m_Corrector = 0;
	m_Sliding = false;
	m_BrakesLightOn = false;
	m_HealthTexture = 0;
	m_TakenDamageUpsideDown = false;

	GameUserData* data = new GameUserData;
	data->objType = OBJTYPE_ENTITY;
	data->entity = this;

	// player body
	b3BodyDef bodyDef = b3DefaultBodyDef();
	bodyDef.type = b3_dynamicBody;
	bodyDef.position = (b3Vec3){ f32tof(m_X), f32tof(m_Y), f32tof(m_Z) };
	bodyDef.userData = data;
	m_BodyId = b3CreateBody(world->GetB3World(), &bodyDef);

	// player shape
	// to-do: don't hardcode this
	m_BoxHull = b3MakeBoxHull(0.00285f * SCALE_VERTICES, 0.00222f * SCALE_VERTICES, 0.0055f * SCALE_VERTICES);
	b3ShapeDef shapeDef = b3DefaultShapeDef();
	shapeDef.userData = data;
	//shapeDef.density = 3.0f;
	shapeDef.baseMaterial.restitution = 0.0f;
	shapeDef.baseMaterial.friction = 0.3f;
	b3ShapeId shape = b3CreateHullShape(m_BodyId, &shapeDef, &m_BoxHull.base);
	b3Shape_EnableContactEvents(shape, true);

	// Keep vehicle upright
	{
		b3ParallelJointDef parallelJointDef = b3DefaultParallelJointDef();
		parallelJointDef.base.bodyIdA = world->GetCollider()->GetBody();
		parallelJointDef.base.bodyIdB = m_BodyId;
		parallelJointDef.base.localFrameA.q = b3ComputeQuatBetweenUnitVectors( b3Vec3_axisZ, b3Vec3_axisY );
		parallelJointDef.base.localFrameB.q = b3ComputeQuatBetweenUnitVectors( b3Vec3_axisZ, b3Vec3_axisY );
		parallelJointDef.base.drawScale = 2.0f;
		parallelJointDef.base.collideConnected = true;
		parallelJointDef.hertz = 0.3f;
		parallelJointDef.dampingRatio = 1.0f;
		b3CreateParallelJoint( world->GetB3World(), &parallelJointDef );
	}
}

void CPlayer::HandleInput()
{
	int keys = Engine().Input()->Held();

	if (m_Fly)
	{
		m_FaceAngle += (keys & CInput::LEFT) ? 512 : (keys & CInput::RIGHT) ? -512 : 0;
		m_Y += (keys & CInput::UP) ? 2 : (keys & CInput::DOWN) ? -2 : 0;
		if (keys & CInput::OK)
		{
			int sine = sinLerp(m_FaceAngle) >> 8;
			int cosine = cosLerp(m_FaceAngle) >> 8;

			m_X -= sine;
			m_Z -= cosine;
		}
		else if (keys & CInput::BACK)
		{
			int sine = sinLerp(m_FaceAngle) >> 8;
			int cosine = cosLerp(m_FaceAngle) >> 8;

			m_X += sine;
			m_Z += cosine;
		}
		printf("%.4f %.4f %.4f\n", f32tof(m_X), f32tof(m_Y), f32tof(m_Z));
		return;
	}

	if (!b3Body_IsValid(m_BodyId) || !m_Grounded)
		return;

	int controls[2] = {0};
	if (keys & CInput::OK) ++controls[0];
	if (keys & CInput::BACK) --controls[0];
	if (keys & CInput::LEFT) --controls[1];
	if (keys & CInput::RIGHT) ++controls[1];
	m_Controls[0] = controls[0];
	m_Controls[1] = controls[1];
	m_ControlHandBrake = keys & CInput::ACTION;
}

void CPlayer::Update()
{
	CCar::Update();

	b3Quat rot = b3Body_GetRotation(m_BodyId);
	b3Vec3 forward = {0, 0, -1};
	b3Vec3 up = {0, 1, 0};
	b3Vec3 currentFwd  = b3RotateVector( rot, forward );
	b3Vec3 currentAxis = b3RotateVector( rot, up );
	b3Vec3 currentRight = b3Cross(currentFwd, currentAxis);

	b3Vec3 currentVel = b3Body_GetLinearVelocity(m_BodyId);
	m_CurrentSpeed = ftof32(b3Dot(currentVel, currentFwd));
	m_SlideSpeed = ftof32(b3Dot(currentVel, currentRight));
	m_FallSpeed = ftof32(b3Dot(currentVel, currentAxis));
	int propSpeed = b3MinInt(divf32(abs(m_CurrentSpeed), m_MaxSpeed), itof32(1));
	b3Vec3 angularVel = b3Body_GetAngularVelocity(m_BodyId);
	int mass = itof32(30);

	// check if car is on its' side or completely flipped
	float theDot = b3Dot(currentAxis, up);
	m_UpsideDown = theDot < 0.5f ? m_UpsideDown+1 : 0;

	if (m_UpsideDown >= m_CorrectorActivation)
	{
		// respawn car
		b3Vec3 pos = b3Body_GetPosition(m_BodyId);
		pos.y += 0.5f;

		b3Vec3 axis = {0, -1, 0};

		b3Body_SetTransform(m_BodyId, pos, b3MakeQuatFromAxisAngle(axis, -b3Atan2(-m_FaceDir.z, m_FaceDir.x) + B3_PI/2));
		b3Body_SetAngularVelocity(m_BodyId, b3Vec3_zero);
		b3Body_SetLinearVelocity(m_BodyId, b3Vec3_zero);
	}

	if (m_Grounded && m_UpsideDown <= 0)
	{
		int turnGain = 0;

		// control handbrake
		if (m_Controls[0] < 0 && m_CurrentSpeed > divf32(m_MaxSpeed, ftof32(3.f)))
		{
			m_Sliding = true;
			turnGain = mulf32(itof32(5), m_TurnGain);
		}
		else
		{
			m_Sliding = false;
			turnGain = m_TurnGain;
		}

		// If going forward we want to reach our Max Speed
		if (m_Controls[0] > 0)
		{
			int diff = m_MaxSpeed - m_CurrentSpeed;
			int imp = mulf32(mulf32(mulf32(diff, m_AccGain), mass), m_Grip);
			//printf("%d %d %d %d - %f\n", diff, m_AccGain, mass, m_Grip, f32tof(imp));
			b3Body_ApplyLinearImpulseToCenter(m_BodyId, b3MulSV(f32tof(imp), currentFwd), true);
		}

		// If reversing we reach -Max Speed
		// Don't do this if holding handbrake button
		if (m_Controls[0] < 0 && !m_Sliding)
		{
			int diff = -m_MaxRetroSpeed - m_CurrentSpeed;
			int imp = mulf32(mulf32(mulf32(diff, m_DecGain), mass), m_Grip);
			b3Body_ApplyLinearImpulseToCenter(m_BodyId, b3MulSV(f32tof(imp), currentFwd), true);
		}

		// If braking we reach 0
		if (m_ControlHandBrake)
		{
		  int imp = mulf32(-m_CurrentSpeed, mulf32(m_BrakeGain, mass));
		  b3Body_ApplyLinearImpulseToCenter(m_BodyId, b3MulSV(f32tof(imp), currentFwd), true);
		}

		// Check if we can turn.
		// We check if the magnitude of our angular velocity is less than our max turn speed
		// Max Turning speed depends on velocity
		int mTS = b3MinInt( abs(m_CurrentSpeed), mulf32((itof32(1) - propSpeed), m_MaxTurnSpeed) );
		bool canTurn = ftof32(b3AbsFloat(b3Dot(angularVel, currentAxis))) < mTS;

		// If we can turn and we're turning left
		if (canTurn)
		{
			if (m_Controls[1] < 0)
			{
				// Apply an angular impulse to turn us left
				int imp = turnGain;
				if (m_Controls[0] < 0) imp = -imp;
				b3Body_ApplyAngularImpulse(m_BodyId, b3MulSV(f32tof(imp), currentAxis), true);
			}

			// If we can turn and we're turning right
			if (m_Controls[1] > 0)
			{
				// Apply an angular impulse to turn us right
				int imp = -turnGain;
				if (m_Controls[0] < 0) imp = -imp;
				b3Body_ApplyAngularImpulse(m_BodyId, b3MulSV(f32tof(imp), currentAxis), true);
			}
		}

		// Work out how fast we're sliding left/right
		// An compensate according to the grip property
		// We just allow the car to slide if its braking
		if (!m_ControlHandBrake && !m_Sliding)
		{
		  int imp = mulf32(-m_SlideSpeed, mulf32(mass, m_Grip));
		  b3Body_ApplyLinearImpulseToCenter(m_BodyId, b3MulSV(f32tof(imp), currentRight), true);
		}

		/*
		// compensate direction if we haven't already
		// applied an angular impulse
		if (!canTurn || !m_Controls[1])
		{
			//imp = currentAxis * angularVel.dot(currentAxis) * (-pReTurnGain * mass)
			int imp = mulf32(ftof32(b3Dot(angularVel, currentAxis)), mulf32(-m_ReTurnGain, mass));
			b3Body_ApplyAngularImpulse(m_BodyId, b3MulSV(f32tof(imp), currentAxis), true);
		}
		*/
	}
}
