#include "world.h"

#include <fixed.h>
#include <engine/engine.h>
#include "mesh/collider.h"
#include "mesh/renderer.h"
#include "entity.h"
#include "camera.h"
#include "inputcontroller.h"

CWorld::CWorld(std::string modelFile, std::string skyFile)
{
	b3WorldDef worldDef = b3DefaultWorldDef();
	worldDef.gravity = (b3Vec3){ 0.0f, -3.2f, 0.0f };
	worldDef.enableSleep = false;
	m_WorldId = b3CreateWorld(&worldDef);

	m_pModel = new CMeshRenderer(modelFile+".obj");
	m_pSky = new CMeshRenderer(skyFile+".obj", false);
	m_pCollider = new CMeshCollider(modelFile+"_coll.obj", m_WorldId);
	m_pCamera = new CCamera;

	m_pFirstEntity = 0;
}

CWorld::~CWorld()
{
	for (CEntity* p = m_pFirstEntity; p;)
	{
		CEntity* next = p->m_pNextEntity;
		delete p;
		p = next;
	}
	delete m_pModel;
	delete m_pSky;
	delete m_pCollider;
	b3DestroyWorld(m_WorldId);
}

void CWorld::AddEntity(CEntity* pEnt)
{
	if (!m_pFirstEntity)
	{
		m_pFirstEntity = pEnt;
		return;
	}

	LastEntity()->m_pNextEntity = pEnt;
}

void CWorld::Update()
{
	CInputController::ins().Update();

	static float timeStep = 1.0f / 30.0f;
	static int subStepCount = 4;

	b3World_Step(m_WorldId, timeStep, subStepCount);

	b3ContactEvents contactEvents = b3World_GetContactEvents(m_WorldId);
	for (int i = 0; i < contactEvents.beginCount; ++i)
	{
		b3ContactBeginTouchEvent* beginEvent = contactEvents.beginEvents + i;
		GameUserData* pDataA = reinterpret_cast<GameUserData*>(b3Shape_GetUserData(beginEvent->shapeIdA));
		GameUserData* pDataB = reinterpret_cast<GameUserData*>(b3Shape_GetUserData(beginEvent->shapeIdB));
		if (pDataA->objType == OBJTYPE_ENTITY) pDataA->entity->OnContactStart(pDataB);
		if (pDataB->objType == OBJTYPE_ENTITY) pDataB->entity->OnContactStart(pDataA);
	}
	for (int i = 0; i < contactEvents.endCount; ++i)
	{
		b3ContactEndTouchEvent* endEvent = contactEvents.endEvents + i;
		GameUserData* pDataA = reinterpret_cast<GameUserData*>(b3Shape_GetUserData(endEvent->shapeIdA));
		GameUserData* pDataB = reinterpret_cast<GameUserData*>(b3Shape_GetUserData(endEvent->shapeIdB));
		if (pDataA->objType == OBJTYPE_ENTITY) pDataA->entity->OnContactEnd(pDataB);
		if (pDataB->objType == OBJTYPE_ENTITY) pDataB->entity->OnContactEnd(pDataA);
	}

	for (CEntity* p = m_pFirstEntity; p;)
	{
		while (p && p->m_Destroy)
		{
			CEntity* next = p->m_pNextEntity;
			OnDestroy(p);
			p = next;
		}
		if (!p) break;

		p->Update();
		p = p->m_pNextEntity;
	}
}

void CWorld::Render()
{
	m_pCamera->Update();

	int* camPos = m_pCamera->Pos();

	Engine().Graphics()->PushMatrix();
	Engine().Graphics()->Translate(camPos[0], camPos[1]+ftof32(0.225f), camPos[2]);
	Engine().Graphics()->Scale(ftof32(9.3f), itof32(11), ftof32(9.3f));
	m_pSky->Render();
	Engine().Graphics()->PopMatrix();

	m_pModel->Render();

	for (CEntity* p = m_pFirstEntity; p; p = p->m_pNextEntity)
		p->Render();
}

void CWorld::OnDestroy(CEntity* pEnt)
{
	if (pEnt->m_pPrevEntity)
	{
		pEnt->m_pPrevEntity->m_pNextEntity = pEnt->m_pNextEntity;
	}
	if (pEnt->m_pNextEntity)
	{
		pEnt->m_pNextEntity->m_pPrevEntity = pEnt->m_pPrevEntity;
	}
	if (pEnt == m_pFirstEntity)
	{
		m_pFirstEntity = 0;
	}
	delete pEnt;
}

CEntity* CWorld::FirstEntity()
{
	return m_pFirstEntity;
}

CEntity* CWorld::LastEntity()
{
	if (!m_pFirstEntity) return 0;

	CEntity* p = m_pFirstEntity;
	while(p)
	{
		if (!p->m_pNextEntity)
			break;
		p = p->m_pNextEntity;
	}
	return p;
}

CEntity* CWorld::FindEntity(int type, CEntity* start)
{
	CEntity* current = (start) ? start->m_pNextEntity : m_pFirstEntity;
	while (current)
	{
		if (current->GetType() == type)
			return current;
		current = current->m_pNextEntity;
	}
	return 0;
}
