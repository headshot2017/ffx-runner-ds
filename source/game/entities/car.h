#ifndef CAR_H_INCLUDED
#define CAR_H_INCLUDED

#include <game/entity.h>

class CMeshRenderer;

class CCar : public CEntity
{
public:
	CCar(CWorld* world, int type, int x, int y, int z);
	~CCar();

	virtual void OnContactStart(GameUserData* other);
	virtual void OnContactEnd(GameUserData* other);

	virtual void Update();
	void Render();

protected:
	bool m_Grounded;
	int m_Controls[2];
	bool m_ControlHandBrake;

	CMeshRenderer* m_pModel;
	int m_Offset[3];

	b3BoxHull m_BoxHull;
	b3Vec3 m_FaceDir;
};

#endif // CAR_H_INCLUDED
