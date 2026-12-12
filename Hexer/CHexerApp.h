/*******************************************************************************
* Copyright © 2023-present Jovibor https://github.com/jovibor/                 *
* Hexer is a Hexadecimal Editor for Windows platform.                          *
* Official git repository: https://github.com/jovibor/Hexer/                   *
* This software is available under "The Hexer License", see the LICENSE file.  *
*******************************************************************************/
#pragma once
#include <afxcontrolbars.h>
#include "HexCtrl.h"

import Utility;
import AppSettings;

class CHexerApp final : public CWinAppEx {
public:
	int ExitInstance()override;
	BOOL InitInstance()override;
	void NotifyTabsOnSettingsChange();
	afx_msg void OnFileOpenFile();
	[[nodiscard]] auto GetAppSettings() -> CAppSettings&;
	[[nodiscard]] auto GetClassName()const -> LPCWSTR;
	auto OpenDocumentCustom(LPCWSTR pwszPath, bool fDontLNK) -> CDocument*;
	auto OpenDocumentCustom(const ut::DATAOPEN& dos) -> CDocument*;
	auto OpenDocumentFile(LPCWSTR pwszPath) -> CDocument* override;
private:
	afx_msg void OnAppAbout();
	afx_msg void OnFileNewFile();
	afx_msg void OnFileOpenDevice();
	afx_msg void OnFileOpenProcess();
	afx_msg void OnToolsSettings();
	afx_msg void OnFileRFL(UINT uID);
	BOOL LoadState(LPCTSTR lpszSectionName = nullptr, CFrameImpl* pFrameImpl = nullptr)override;
	BOOL SaveState(LPCTSTR lpszSectionName = nullptr, CFrameImpl* pFrameImpl = nullptr)override;
	BOOL StoreWindowPlacement(const CRect& rectNormalPosition, int nFlags, int nShowCmd)override;
	DECLARE_MESSAGE_MAP();
private:
	CAppSettings m_stAppSettings;
	bool m_fMainAppInSingleAppMode { false };
};

extern CHexerApp theApp;