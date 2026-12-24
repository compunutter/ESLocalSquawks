#pragma once

#include "Plugin.hpp"

class CLocalSquawksScreen : public EuroScopePlugIn::CRadarScreen
{
public:
	explicit CLocalSquawksScreen(CLocalSquawksPlugin* plugin);
	virtual ~CLocalSquawksScreen();

	inline virtual void OnAsrContentToBeClosed(void)
	{
		delete this;
	}

	virtual void OnRefresh(HDC hDC, int Phase);
	virtual void OnAsrContentLoaded(bool Loaded);
	virtual void OnAsrContentToBeSaved(void);
	virtual void OnClickScreenObject(int ObjectType, const char* sObjectId, POINT Pt, RECT Area, int Button);
	virtual void OnDoubleClickScreenObject(int ObjectType, const char* sObjectId, POINT Pt, RECT Area, int Button);
	virtual void OnMoveScreenObject(int ObjectType, const char* sObjectId, POINT Pt, RECT Area, bool Released);
	virtual void OnButtonDownScreenObject(int ObjectType, const char* sObjectId, POINT Pt, RECT Area, int Button);
	virtual void OnFunctionCall(int FunctionId, const char* sItemString, POINT Pt, RECT Area);

	void Detach();
	void Persist();

private:
	bool ParseStored(const char* text, int& value) const;

	CLocalSquawksPlugin* m_Plugin;
	int m_X;
	int m_Y;
	bool m_Grabbed;
	int m_GrabDx;
	int m_GrabDy;
};
