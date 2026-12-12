/*******************************************************************************
* Copyright © 2023-present Jovibor https://github.com/jovibor/                 *
* Hexer is a Hexadecimal Editor for Windows platform.                          *
* Official git repository: https://github.com/jovibor/Hexer/                   *
* This software is available under "The Hexer License", see the LICENSE file.  *
*******************************************************************************/
module;
#include <SDKDDKVer.h>
#include "resource.h"
#include "sqlite3.h"
#include <afxwin.h>
#include "HexCtrl.h"
#include <cassert>
export module AppSettings;

#ifdef _DEBUG
#define SQLITE_LIBNAME "dep\\sqlite\\sqlite3d.lib"
#else
#define SQLITE_LIBNAME "dep\\sqlite\\sqlite3.lib"
#endif
#pragma comment (lib, SQLITE_LIBNAME)

import std;
import Utility;

using uptr_stmt = std::unique_ptr < sqlite3_stmt, decltype([](sqlite3_stmt* pSTMT) {
	auto res = sqlite3_finalize(pSTMT);
	assert(res == SQLITE_OK); }) > ;
using VecDataOpen = std::vector<ut::DATAOPEN>;
using SpnDataOpen = std::span<const ut::DATAOPEN>;

//CAppSettingsRFL.
class CAppSettingsRFL final //Recent Files List.
{
public:
	CAppSettingsRFL() = default;
	void AddToList(const ut::DATAOPEN& dos);
	void ClearList();
	[[nodiscard]] auto GetDataFromMenuID(UINT uID)const -> ut::DATAOPEN;
	void Initialize(sqlite3* pDB, HMENU hMenu, int iIDMenuFirst, int iMaxEntry,
		HBITMAP hBMPFile, HBITMAP hBMPDevice, HBITMAP hBMPProcess);
	[[nodiscard]] bool IsEmpty()const;
	[[nodiscard]] bool IsInitialized()const;
	void RemoveFromList(const ut::DATAOPEN& dos);
	void SetRFLSize(DWORD dwRFLSize);
	void SaveSettings(sqlite3* pDB)const;
	void UpdateMenuIcons(HBITMAP hBMPFile, HBITMAP hBMPDevice, HBITMAP hBMPProcess);
	[[nodiscard]] static auto DBLoadRecentFiles(sqlite3* pDB) -> VecDataOpen;
	static void DBSaveRecentFiles(sqlite3* pDB, SpnDataOpen spnDataOpen);
private:
	void RebuildRFLMenu();
	void UpdateMenuIcons();
private:
	VecDataOpen m_vecRFL;      //Recent Files List data.
	HMENU m_hMenu { };
	HBITMAP m_hBMPFile { };    //Bitmap for file icon.
	HBITMAP m_hBMPDevice { };  //Bitmap for device icon.
	HBITMAP m_hBMPProcess { }; //Bitmap for process icon.
	DWORD m_dwRFLSize { };     //RFL maximum size.
	int m_iIDMenuFirst { };
	bool m_fInit { };
};

void CAppSettingsRFL::AddToList(const ut::DATAOPEN& dos) {
	assert(m_fInit);
	if (!m_fInit)
		return;

	using enum ut::EOpenMode;

	//Remove any duplicates. Processes can have same names but different IDs.
	std::erase_if(m_vecRFL, [&dos](const ut::DATAOPEN& refData) { return refData == dos; });
	const auto eOpenMode = dos.eOpenMode == NEW_FILE ? OPEN_FILE : dos.eOpenMode;
	m_vecRFL.emplace(m_vecRFL.begin(), ut::DATAOPEN {
		.wstrDataPath { dos.wstrDataPath }, .wstrFriendlyName { dos.wstrFriendlyName },
		.dwProcID { dos.dwProcID }, .eOpenMode { eOpenMode } });

	if (m_vecRFL.size() > m_dwRFLSize) {
		m_vecRFL.resize(m_dwRFLSize);
	}

	RebuildRFLMenu();
}

void CAppSettingsRFL::ClearList() {
	assert(m_fInit);
	if (!m_fInit)
		return;

	m_vecRFL.clear();
	RebuildRFLMenu();
}

auto CAppSettingsRFL::GetDataFromMenuID(UINT uID)const->ut::DATAOPEN {
	assert(m_fInit);
	if (!m_fInit)
		return { };

	const auto uIndex = uID - m_iIDMenuFirst;
	if (uIndex >= m_vecRFL.size())
		return { };

	return m_vecRFL[uIndex];
}

void CAppSettingsRFL::Initialize(sqlite3* pDB, HMENU hMenu, int iIDMenuFirst, int iMaxEntry,
	HBITMAP hBMPFile, HBITMAP hBMPDevice, HBITMAP hBMPProcess) {
	assert(IsMenu(hMenu));
	if (!IsMenu(hMenu)) {
		return;
	}

	m_hMenu = hMenu;
	m_iIDMenuFirst = iIDMenuFirst;
	m_dwRFLSize = std::clamp(iMaxEntry, 0, 20);
	m_hBMPFile = hBMPFile;
	m_hBMPDevice = hBMPDevice;
	m_hBMPProcess = hBMPProcess;
	m_fInit = true;
	m_vecRFL = DBLoadRecentFiles(pDB);

	if (m_vecRFL.size() > m_dwRFLSize) {
		m_vecRFL.resize(m_dwRFLSize);
	}

	RebuildRFLMenu();
}

bool CAppSettingsRFL::IsEmpty()const {
	assert(m_fInit);
	if (!m_fInit)
		return true;

	return m_vecRFL.empty();
}

bool CAppSettingsRFL::IsInitialized()const {
	return m_fInit;
}

void CAppSettingsRFL::RemoveFromList(const ut::DATAOPEN& dos) {
	assert(m_fInit);
	if (!m_fInit)
		return;

	std::erase_if(m_vecRFL, [&dos](const ut::DATAOPEN& refData) { return refData == dos; });
	RebuildRFLMenu();
}

void CAppSettingsRFL::SetRFLSize(DWORD dwRFLSize) {
	assert(m_fInit);
	if (!m_fInit)
		return;

	m_dwRFLSize = dwRFLSize;
	if (m_vecRFL.size() > m_dwRFLSize) {
		m_vecRFL.resize(m_dwRFLSize);
	}

	RebuildRFLMenu();
}

void CAppSettingsRFL::SaveSettings(sqlite3* pDB)const {
	assert(m_fInit);
	if (!m_fInit)
		return;

	DBSaveRecentFiles(pDB, m_vecRFL);
}

void CAppSettingsRFL::UpdateMenuIcons(HBITMAP hBMPFile, HBITMAP hBMPDevice, HBITMAP hBMPProcess) {
	assert(m_fInit);
	if (!m_fInit)
		return;

	m_hBMPFile = hBMPFile;
	m_hBMPDevice = hBMPDevice;
	m_hBMPProcess = hBMPProcess;
	UpdateMenuIcons();
}

auto CAppSettingsRFL::DBLoadRecentFiles(sqlite3* pDB)->VecDataOpen {
	const auto sqlSelect = L"Select * FROM RecentFiles";
	uptr_stmt pSTMT;
	auto res = sqlite3_prepare16_v2(pDB, sqlSelect, -1, std::out_ptr(pSTMT), nullptr);
	assert(res == SQLITE_OK);

	VecDataOpen vecDataOpen;
	while (sqlite3_step(pSTMT.get()) == SQLITE_ROW) {
		const auto pwszFilePath = reinterpret_cast<const wchar_t*>(sqlite3_column_text16(pSTMT.get(), 0)); //FilePath.
		const auto dwProcID = sqlite3_column_int(pSTMT.get(), 1);  //ProcID.
		const auto eOpenMode = sqlite3_column_int(pSTMT.get(), 2); //EOpenMode.
		vecDataOpen.emplace_back(ut::DATAOPEN { .wstrDataPath { pwszFilePath },
			.dwProcID { static_cast<DWORD>(dwProcID) }, .eOpenMode { static_cast<ut::EOpenMode>(eOpenMode) } });
	}

	return vecDataOpen;
}

void CAppSettingsRFL::DBSaveRecentFiles(sqlite3* pDB, SpnDataOpen spnDataOpen) {
	//Remove all from RecentFiles.
	const auto sqlDelete = L"DELETE FROM RecentFiles;";
	uptr_stmt pSTMT;
	auto res = sqlite3_prepare16_v2(pDB, sqlDelete, -1, std::out_ptr(pSTMT), nullptr);
	assert(res == SQLITE_OK);
	res = sqlite3_step(pSTMT.get());
	assert(res == SQLITE_DONE);

	//Save spnDataOpen to DB.
	for (const auto& data : spnDataOpen) {
		const auto sqlInsert = std::format(L"INSERT INTO RecentFiles (FilePath, ProcID, EOpenMode)"
			L"VALUES ('{}','{}','{}');", data.wstrDataPath, data.dwProcID, std::to_underlying(data.eOpenMode));
		res = sqlite3_prepare16_v2(pDB, sqlInsert.data(), -1, std::out_ptr(pSTMT), nullptr);
		assert(res == SQLITE_OK);
		res = sqlite3_step(pSTMT.get());
		assert(res == SQLITE_DONE);
	}
}


//CAppSettingsRFL private methods.

void CAppSettingsRFL::RebuildRFLMenu() {
	using enum ut::EOpenMode;
	assert(m_fInit);
	if (!m_fInit)
		return;

	while (::GetMenuItemCount(m_hMenu) > 0) {
		::DeleteMenu(m_hMenu, 0, MF_BYPOSITION); //Removing all RFL menu items.
	}

	for (const auto& [idx, vec] : m_vecRFL | std::views::enumerate) {
		if (idx >= m_dwRFLSize) //Adding no more than m_dwRFLSize.
			break;

		std::wstring wstrMenu;
		if (vec.eOpenMode == OPEN_PROC) {
			wstrMenu = std::format(L"{} {}: {} (ID: {})", idx + 1, ut::GetWstrEOpenMode(vec.eOpenMode), vec.wstrDataPath,
				vec.dwProcID);
		}
		else {
			wstrMenu = std::format(L"{} {}: {}", idx + 1, ut::GetWstrEOpenMode(vec.eOpenMode), vec.wstrDataPath);
		}

		const auto uMenuID = static_cast<UINT>(m_iIDMenuFirst + idx);
		::AppendMenuW(m_hMenu, MF_STRING, uMenuID, wstrMenu.data());
	}

	::AppendMenuW(m_hMenu, MF_SEPARATOR, 0, nullptr);
	::AppendMenuW(m_hMenu, MF_STRING, IDM_FILE_RFL_CLEARLIST, L"Clear List");
	UpdateMenuIcons();
}

void CAppSettingsRFL::UpdateMenuIcons() {
	for (const auto& [idx, vec] : m_vecRFL | std::views::enumerate) {
		if (idx >= m_dwRFLSize) //Adding not more than m_dwRFLSize.
			break;

		using enum ut::EOpenMode;
		HBITMAP hBmp { };
		switch (vec.eOpenMode) {
		case OPEN_FILE:
			hBmp = m_hBMPFile;
			break;
		case OPEN_DRIVE:
		case OPEN_VOLUME:
		case OPEN_PATH:
			hBmp = m_hBMPDevice;
			break;
		case OPEN_PROC:
			hBmp = m_hBMPProcess;
			break;
		default:
			break;
		}

		const MENUITEMINFOW mii { .cbSize { sizeof(MENUITEMINFOW) }, .fMask { MIIM_BITMAP }, .hbmpItem { hBmp } };
		const auto uMenuID = static_cast<UINT>(m_iIDMenuFirst + idx);
		::SetMenuItemInfoW(m_hMenu, uMenuID, FALSE, &mii);
	}
}


//CAppSettings.
export class CAppSettings final {
public:
	using VecHexTemplateFiles = std::vector<std::wstring>;
	using VecHexBkm = std::vector<HEXCTRL::HEXBKM>;
	using uptr_sqlite = std::unique_ptr < sqlite3, decltype([](sqlite3* pDB) {
		auto res = sqlite3_close(pDB);
		assert(res == SQLITE_OK); }) > ;
	struct PANESETTINGS {
		std::uint32_t u32PaneID { };
		std::uint64_t u64Data { };
		RECT          rc { };
		bool          fVisible { false };
		bool          fActive { false };
		bool          fFloating { false };
	};
	enum class EOnStartup :std::uint8_t {
		DO_NOTHING, RESTORE_LAST_OPENED, SHOW_NEW_FILE, SHOW_OPEN_FILE, SHOW_OPEN_DEVICE, SHOW_OPEN_PROC
	};
	struct GENERALSETTINGS {
		WINDOWPLACEMENT MainWndPlacement { .length { sizeof(WINDOWPLACEMENT) } };
		DWORD           dwRFLSize { };
		ut::DATAACCESS  stDAC { };
		EOnStartup      eOnStartup { };
		ut::EDataIOMode eDataIOMode { };
		bool            fMultipleInst { }; //0-Single, 1-Multiple.
		bool            fWindowsMenu { };  //1-Show, 0-Don't show.
	};
	struct HEXCTRLSETTINGS {
		LOGFONTW LogFont { };
		HEXCTRL::HEXCOLORS HexColors;
		DWORD    dwCapacity { };
		DWORD    dwDateFormat { };
		DWORD    dwGroupSize { };
		DWORD    dwPageSize { };
		DWORD    dwCharsExtraSpace { };
		float    flScrollRatio { };
		wchar_t  wchUnprintable { }; //Replacement char for unprintable characters.
		wchar_t  wchDateSepar { };   //Date separator.
		bool     fOffsetHex { };
		bool     fHexCharsCaseUpper { };
		bool     fScrollLines { };
		bool     fInfoBar { };
	};
	struct ICONDATA {
		UINT uIDCmd { };
		UINT uIDSVG { };
		HBITMAP hBmp { };
		HICON hIcon { };
		void Clear() {
			if (hBmp != nullptr) {
				::DeleteObject(hBmp);
				hBmp = nullptr;
			}
			if (hIcon != nullptr) {
				::DestroyIcon(hIcon);
				hIcon = nullptr;
			}
		}
	};

	CAppSettings() = default;
	CAppSettings(const CAppSettings&) = delete;
	CAppSettings(CAppSettings&&) = delete;
	CAppSettings& operator=(const CAppSettings&) = delete;
	~CAppSettings() = default;
	[[nodiscard]] auto GetGeneralSettings() -> GENERALSETTINGS&;
	[[nodiscard]] auto GetHexCtrlSettings() -> HEXCTRLSETTINGS&;
	[[nodiscard]] auto GetPaneSettings(UINT u32PaneID) -> PANESETTINGS*;
	[[nodiscard]] auto GetPaneSettings(UINT u32PaneID)const -> const PANESETTINGS*;
	[[nodiscard]] auto GetHexCtrlTemplFiles() -> const VecHexTemplateFiles&;
	[[nodiscard]] auto GetIconDataForCmd(UINT uCMD) -> ICONDATA*;
	[[nodiscard]] auto GetLastOpenFiles()const -> VecDataOpen;
	[[nodiscard]] auto GetSavedBkms(std::wstring_view wsvFileName)const -> VecHexBkm;
	[[nodiscard]] auto GetSavedTemplApplied(std::wstring_view wsvFileName)const -> HEXCTRL::VecHexTemplatesApplied;
	[[nodiscard]] bool IsRFLInitialized()const;
	void LoadSettings(std::wstring_view wsvAppName);
	void OnSettingsChanged();
	void RecreateCMDIcons(int iWidth, int iHeight); //All menu and toolbar icons.
	void RFLAddToList(const ut::DATAOPEN& dos);
	void RFLClearList();
	[[nodiscard]] auto RFLGetDataFromMenuID(UINT uID)const -> ut::DATAOPEN;
	void RFLInitialize(HMENU hMenu, int iIDMenuFirst, HBITMAP hBMPFile, HBITMAP hBMPDevice, HBITMAP hBMPProcess);
	[[nodiscard]] bool RFLIsEmpty()const;
	void RFLRemoveFromList(const ut::DATAOPEN& dos);
	void RFLUpdateMenuIcons(HBITMAP hBMPFile, HBITMAP hBMPDevice, HBITMAP hBMPProcess);
	void SaveBkms(std::wstring_view wsvFileName, HEXCTRL::SpanCHexBkm spnBkm);
	void SaveLastOpenFiles(SpnDataOpen spnDataOpen);
	void SaveSettings();
	void SaveTemplApplied(std::wstring_view wsvFileName, const HEXCTRL::VecHexTemplatesApplied& spnApplied);
	[[nodiscard]] static auto GetGeneralDefs() -> const GENERALSETTINGS&;
	[[nodiscard]] static auto GetHexCtrlDefs() -> const HEXCTRLSETTINGS&;
	[[nodiscard]] static constexpr auto GetPaneIDs() -> std::span<const std::uint32_t>;
private:
	[[nodiscard]] auto GetAppName()const -> const std::wstring&;
	[[nodiscard]] auto GetSQLiteDB()const -> sqlite3*;
	void LoadHexCtrlTemplates();
	void ShowInWindowsContextMenu(bool fShow);
	static void DBCreateTables(sqlite3* pDB);
	[[nodiscard]] static auto DBGetFileIDByName(sqlite3* pDB, std::wstring_view wsvFileName) -> std::int64_t;
	[[nodiscard]] static auto DBLoadBkmForFileID(sqlite3* pDB, std::int64_t i64FileID) -> VecHexBkm;
	static void DBLoadGeneralAndPanesSettings(sqlite3* pDB, GENERALSETTINGS& gSett, std::vector<PANESETTINGS>& vecPanes);
	static void DBLoadHexCtrlSettings(sqlite3* pDB, HEXCTRLSETTINGS& hSett);
	[[nodiscard]] static auto DBLoadLastOpenFiles(sqlite3* pDB) -> VecDataOpen;
	[[nodiscard]] static auto DBLoadTemplApliedForFileID(sqlite3* pDB, std::int64_t i64FileID) -> HEXCTRL::VecHexTemplatesApplied;
	[[nodiscard]] static auto DBOpenDB(const wchar_t* pwszPathDB) -> uptr_sqlite;
	static void DBSaveBkmForFileID(sqlite3* pDB, std::int64_t i64FileID, HEXCTRL::SpanCHexBkm spnHexBkm);
	static void DBSaveGeneralAndPanesSettings(sqlite3* pDB, const GENERALSETTINGS& gSett, std::span<const PANESETTINGS> spnPanes);
	static void DBSaveHexCtrlSettings(sqlite3* pDB, const HEXCTRLSETTINGS& hSett);
	static void DBSaveLastOpenFiles(sqlite3* pDB, SpnDataOpen spnDataOpen);
	static void DBSaveTemplAppliedForFileID(sqlite3* pDB, std::int64_t i64FileID, const HEXCTRL::VecHexTemplatesApplied& vecApplied);
private:
	static std::array<ICONDATA, 12> m_arrIconData;
	CAppSettingsRFL m_stRFL;
	std::vector<PANESETTINGS> m_vecPanesSett;
	GENERALSETTINGS m_stGeneralSett;    //"General" settings data.
	HEXCTRLSETTINGS m_stHexCtrlSett;    //"HexCtrl" settings data.
	VecHexTemplateFiles m_vecHexCtrlTemplFiles; //HexCtrl template files.
	std::wstring m_wstrAppName;         //Application name for registry paths.
	uptr_sqlite m_upSQLiteDB;           //SQLite database pointer.
	int m_iIconWidth { };
	int m_iIconHeight { };
	bool m_fLoaded { false };           //LoadSettings has succeeded.
	bool m_fTemplatesLoaded { false };  //Templates directory scanned.
};

std::array<CAppSettings::ICONDATA, 12> CAppSettings::m_arrIconData {
	ICONDATA { .uIDCmd { IDM_FILE_NEWFILE }, .uIDSVG { IDR_SVG_FILE_NEW } },
	ICONDATA { .uIDCmd { IDM_FILE_OPENFILE }, .uIDSVG { IDR_SVG_FILE_OPEN } },
	ICONDATA { .uIDCmd { IDM_FILE_OPENDEVICE }, .uIDSVG { IDR_SVG_DEVICE_OPEN } },
	ICONDATA { .uIDCmd { IDM_FILE_OPENPROCESS }, .uIDSVG { IDR_SVG_PROCESS_OPEN } },
	ICONDATA { .uIDCmd { IDM_FILE_SAVE }, .uIDSVG { IDR_SVG_SAVE } },
	ICONDATA { .uIDCmd { IDM_TOOLS_SETTINGS }, .uIDSVG { IDR_SVG_SETTINGS } },
	ICONDATA { .uIDCmd { IDM_EDIT_COPYHEX }, .uIDSVG { IDR_SVG_CLPBRD_COPYHEX } },
	ICONDATA { .uIDCmd { IDM_EDIT_PASTEHEX }, .uIDSVG { IDR_SVG_CLPBRD_PASTEHEX } },
	ICONDATA { .uIDCmd { IDM_FIND_SEARCH }, .uIDSVG { IDR_SVG_SEARCH } },
	ICONDATA { .uIDCmd { IDM_VIEW_BKMMGR }, .uIDSVG { IDR_SVG_BKM } },
	ICONDATA { .uIDCmd { IDR_SVG_MODIFY }, .uIDSVG { IDR_SVG_MODIFY } },
	ICONDATA { .uIDCmd { IDR_SVG_FONTCHOOSE }, .uIDSVG { IDR_SVG_FONTCHOOSE } }
};


auto CAppSettings::GetGeneralSettings()->GENERALSETTINGS& {
	return m_stGeneralSett;
}

auto CAppSettings::GetHexCtrlSettings()->HEXCTRLSETTINGS& {
	return m_stHexCtrlSett;
}

auto CAppSettings::GetPaneSettings(UINT u32PaneID)->PANESETTINGS* {
	const auto it = std::ranges::find_if(m_vecPanesSett, [u32PaneID](const PANESETTINGS& ps) {
		return ps.u32PaneID == u32PaneID;
	});
	return it != m_vecPanesSett.end() ? &*it : nullptr;
}

auto CAppSettings::GetPaneSettings(UINT u32PaneID)const->const PANESETTINGS* {
	const auto it = std::ranges::find_if(m_vecPanesSett, [u32PaneID](const PANESETTINGS& ps) {
		return ps.u32PaneID == u32PaneID;
	});
	return it != m_vecPanesSett.end() ? &*it : nullptr;
}

auto CAppSettings::GetHexCtrlTemplFiles()->const VecHexTemplateFiles& {
	if (!m_fTemplatesLoaded) {
		LoadHexCtrlTemplates();
		m_fTemplatesLoaded = true;
	}

	return m_vecHexCtrlTemplFiles;
}

auto CAppSettings::GetIconDataForCmd(UINT uCmd)->ICONDATA* {
	const auto it = std::ranges::find_if(m_arrIconData, [uCmd](const ICONDATA& data) {
		return data.uIDCmd == uCmd;	});
	if (it == std::ranges::end(m_arrIconData)) {
		return nullptr;
	}

	if (it->hBmp == nullptr && m_iIconWidth > 0 && m_iIconHeight > 0) {
		it->hBmp = ut::SVGToBmp(it->uIDSVG, m_iIconWidth, m_iIconHeight);
		it->hIcon = ut::HICONFromHBITMAP(it->hBmp);
	}

	return &*it;
}

auto CAppSettings::GetLastOpenFiles()const->VecDataOpen {
	assert(m_fLoaded);
	if (!m_fLoaded)
		return { };

	return DBLoadLastOpenFiles(GetSQLiteDB());
}

auto CAppSettings::GetSavedBkms(std::wstring_view wsvFileName)const->VecHexBkm {
	assert(m_fLoaded);
	if (!m_fLoaded)
		return { };

	const auto pDB = GetSQLiteDB();
	return DBLoadBkmForFileID(pDB, DBGetFileIDByName(pDB, wsvFileName));
}

auto CAppSettings::GetSavedTemplApplied(std::wstring_view wsvFileName)const->HEXCTRL::VecHexTemplatesApplied {
	assert(m_fLoaded);
	if (!m_fLoaded)
		return { };

	const auto pDB = GetSQLiteDB();
	return DBLoadTemplApliedForFileID(pDB, DBGetFileIDByName(pDB, wsvFileName));
}

bool CAppSettings::IsRFLInitialized()const {
	return m_stRFL.IsInitialized();
}

void CAppSettings::LoadSettings(std::wstring_view wsvAppName) {
	assert(!wsvAppName.empty());
	if (wsvAppName.empty()) {
		return;
	}

	if (m_upSQLiteDB == nullptr) {
		::CreateDirectoryW(ut::GetLocalAppDataDir().data(), nullptr);
		m_upSQLiteDB = DBOpenDB(ut::GetSQLiteDBPath(true).data());
		DBCreateTables(m_upSQLiteDB.get());
	}

	m_wstrAppName = wsvAppName;

	//Filling all the default settings first, then load from the SQLite database.
	GetGeneralSettings() = GetGeneralDefs();
	GetHexCtrlSettings() = GetHexCtrlDefs();
	m_vecPanesSett.clear();
	for (const auto u32PaneID : GetPaneIDs()) {
		m_vecPanesSett.emplace_back(PANESETTINGS { .u32PaneID { u32PaneID } });
	}

	const auto pDB = GetSQLiteDB();
	DBLoadGeneralAndPanesSettings(pDB, GetGeneralSettings(), m_vecPanesSett);
	DBLoadHexCtrlSettings(pDB, GetHexCtrlSettings());

	m_fLoaded = true;
}

void CAppSettings::OnSettingsChanged() {
	ShowInWindowsContextMenu(m_stGeneralSett.fWindowsMenu);
	m_stRFL.SetRFLSize(m_stGeneralSett.dwRFLSize);
}

void CAppSettings::RecreateCMDIcons(int iWidth, int iHeight) {
	if (m_iIconWidth == iWidth && m_iIconHeight == iHeight) {
		return;
	}

	m_iIconWidth = iWidth;
	m_iIconHeight = iHeight;

	for (auto& data : m_arrIconData) {
		data.Clear();
	}
}

void CAppSettings::RFLAddToList(const ut::DATAOPEN& dos) {
	assert(m_fLoaded);
	if (!m_fLoaded)
		return;

	m_stRFL.AddToList(dos);
}

void CAppSettings::RFLClearList() {
	m_stRFL.ClearList();
}

auto CAppSettings::RFLGetDataFromMenuID(UINT uID)const->ut::DATAOPEN {
	assert(m_fLoaded);
	if (!m_fLoaded)
		return { };

	return m_stRFL.GetDataFromMenuID(uID);
}

void CAppSettings::RFLInitialize(HMENU hMenu, int iIDMenuFirst, HBITMAP hBMPFile, HBITMAP hBMPDevice, HBITMAP hBMPProcess) {
	assert(m_fLoaded);
	if (!m_fLoaded)
		return;

	m_stRFL.Initialize(GetSQLiteDB(), hMenu, iIDMenuFirst, GetGeneralSettings().dwRFLSize,
		hBMPFile, hBMPDevice, hBMPProcess);
}

bool CAppSettings::RFLIsEmpty()const {
	return m_stRFL.IsEmpty();
}

void CAppSettings::RFLRemoveFromList(const ut::DATAOPEN& dos) {
	assert(m_fLoaded);
	if (!m_fLoaded)
		return;

	m_stRFL.RemoveFromList(dos);
}

void CAppSettings::RFLUpdateMenuIcons(HBITMAP hBMPFile, HBITMAP hBMPDevice, HBITMAP hBMPProcess) {
	m_stRFL.UpdateMenuIcons(hBMPFile, hBMPDevice, hBMPProcess);
}

void CAppSettings::SaveBkms(std::wstring_view wsvFileName, HEXCTRL::SpanCHexBkm spnBkm) {
	const auto pDB = GetSQLiteDB();
	const auto i64FileID = DBGetFileIDByName(pDB, wsvFileName);
	DBSaveBkmForFileID(pDB, i64FileID, spnBkm);
}

void CAppSettings::SaveLastOpenFiles(SpnDataOpen spnDataOpen) {
	const auto pDB = GetSQLiteDB();
	DBSaveLastOpenFiles(pDB, spnDataOpen);
}

void CAppSettings::SaveSettings() {
	const auto pDB = GetSQLiteDB();
	sqlite3_exec(pDB, "BEGIN TRANSACTION;", nullptr, nullptr, nullptr);

	m_stRFL.SaveSettings(pDB);
	DBSaveGeneralAndPanesSettings(pDB, GetGeneralSettings(), m_vecPanesSett);
	DBSaveHexCtrlSettings(pDB, GetHexCtrlSettings());

	sqlite3_exec(pDB, "COMMIT;", nullptr, nullptr, nullptr);
}

void CAppSettings::SaveTemplApplied(std::wstring_view wsvFileName, const HEXCTRL::VecHexTemplatesApplied& spnApplied) {
	const auto pDB = GetSQLiteDB();
	const auto i64FileID = DBGetFileIDByName(pDB, wsvFileName);
	DBSaveTemplAppliedForFileID(pDB, i64FileID, spnApplied);
}

auto CAppSettings::GetGeneralDefs()->const GENERALSETTINGS& {
	static const GENERALSETTINGS defs { .dwRFLSize { 20 }, .stDAC { 0 }, .eOnStartup { EOnStartup::DO_NOTHING },
		.eDataIOMode { ut::EDataIOMode::DATA_MMAP }, .fMultipleInst { false }, .fWindowsMenu { false } };
	return defs;
}

auto CAppSettings::GetHexCtrlDefs()->const HEXCTRLSETTINGS& {
	static const HEXCTRLSETTINGS defs { .LogFont { .lfHeight { -ut::FontPixelsFromPoints(11) },
		.lfPitchAndFamily { FIXED_PITCH }, .lfFaceName { L"Consolas" } }, //HexCtrl default font.
		.dwCapacity { 16UL }, .dwDateFormat { 0xFFFFFFFFUL }, .dwGroupSize { 1UL }, .dwPageSize { 0UL },
		.dwCharsExtraSpace { 0UL }, .flScrollRatio { 3.0F }, .wchUnprintable { L'.' }, .wchDateSepar { L'/' },
		.fOffsetHex { true }, .fHexCharsCaseUpper { true }, .fScrollLines { true }, .fInfoBar { true } };
	return defs;
}

constexpr auto CAppSettings::GetPaneIDs()->std::span<const std::uint32_t> {
	static constexpr std::uint32_t arr[] { IDC_PANE_DATAINFO, IDC_PANE_BKMMGR, IDC_PANE_DATAINTERP,
		IDC_PANE_TEMPLMGR, IDC_PANE_LOGGER };
	return arr;
}


//CAppSettings Private methods.

auto CAppSettings::GetAppName()const->const std::wstring& {
	return m_wstrAppName;
}

auto CAppSettings::GetSQLiteDB()const->sqlite3* {
	return m_upSQLiteDB.get();
}

void CAppSettings::LoadHexCtrlTemplates() {
	auto wstrDir = ut::GetModuleDir();
	wstrDir += L"\\Templates\\";
	const std::filesystem::path pathTemplates { wstrDir };
	if (!std::filesystem::exists(pathTemplates)) {
		return;
	}

	for (const auto& entry : std::filesystem::directory_iterator { pathTemplates }) {
		if (const auto& path = entry.path(); path.extension() == L".json") { //Add all *.json files.
			m_vecHexCtrlTemplFiles.emplace_back(path.c_str());
		}
	}
}

void CAppSettings::ShowInWindowsContextMenu(bool fShow) {
	const std::wstring wstrAppKey = L"Software\\Classes\\*\\shell\\The Hexer";
	CRegKey regCR;
	if (const auto fOpen = regCR.Open(HKEY_CURRENT_USER, wstrAppKey.data()) == ERROR_SUCCESS; fOpen == fShow)
		return;

	if (fShow) {
		if (regCR.Create(HKEY_CURRENT_USER, wstrAppKey.data()) != ERROR_SUCCESS) {
			assert(true);
			return;
		}

		const auto wstrPath = ut::GetModulePath();
		regCR.SetStringValue(nullptr, L"Open in Hexer");
		regCR.SetStringValue(L"Icon", wstrPath.data());
		const auto wstrCommand = wstrAppKey + L"\\command";
		regCR.Create(HKEY_CURRENT_USER, wstrCommand.data());
		const auto wstrPathReg = std::format(L"\"{}\" \"%1\"", wstrPath);
		regCR.SetStringValue(nullptr, wstrPathReg.data());
	}
	else {
		regCR.Close();
		CRegKey regShell;
		regShell.Open(HKEY_CURRENT_USER, L"Software\\Classes\\*\\shell");
		regShell.RecurseDeleteKey(L"The Hexer");
	}
}

void CAppSettings::DBCreateTables(sqlite3* pDB) {
	const auto sqlCreateAll =
		"CREATE TABLE IF NOT EXISTS Files ("
		"FileID INTEGER PRIMARY KEY,"
		"Name   TEXT NOT NULL UNIQUE);"
		"CREATE TABLE IF NOT EXISTS Bookmarks ("
		"FileID   INTEGER NOT NULL,"
		"VecSpan  TEXT NOT NULL,"
		"Desc     TEXT,"
		"HEXCOLOR INTEGER NOT NULL);"
		"CREATE TABLE IF NOT EXISTS TemplatesApplied ("
		"FileID       INTEGER NOT NULL,"
		"TemplateFile TEXT NOT NULL,"
		"Offset       INTEGER NOT NULL);"
		"CREATE TABLE IF NOT EXISTS SettingsGeneral ("
		"Name TEXT PRIMARY KEY,"
		"Data TEXT NOT NULL);"
		"CREATE TABLE IF NOT EXISTS SettingsHexCtrl ("
		"Name TEXT PRIMARY KEY,"
		"Data TEXT NOT NULL);"
		"CREATE TABLE IF NOT EXISTS LastOpenFiles ("
		"FilePath  TEXT NOT NULL,"
		"ProcID    INTEGER,"
		"EOpenMode INTEGER NOT NULL);"
		"CREATE TABLE IF NOT EXISTS RecentFiles ("
		"FilePath  TEXT NOT NULL,"
		"ProcID    INTEGER,"
		"EOpenMode INTEGER NOT NULL);";

	const auto res = sqlite3_exec(pDB, sqlCreateAll, nullptr, nullptr, nullptr);
	assert(res == SQLITE_OK);
}

auto CAppSettings::DBGetFileIDByName(sqlite3* pDB, std::wstring_view wsvFileName)->std::int64_t {
	const auto sqlSelect = std::format(L"Select FileID FROM Files WHERE Name = '{}'", wsvFileName);
	uptr_stmt pSTMT;
	auto res = sqlite3_prepare16_v2(pDB, sqlSelect.data(), -1, std::out_ptr(pSTMT), nullptr);
	assert(res == SQLITE_OK);

	if (sqlite3_step(pSTMT.get()) == SQLITE_ROW) {
		return sqlite3_column_int64(pSTMT.get(), 0);
	}

	const auto sqlInsert = std::format(L"INSERT INTO Files (Name) VALUES ('{}');", wsvFileName);
	res = sqlite3_prepare16_v2(pDB, sqlInsert.data(), -1, std::out_ptr(pSTMT), nullptr);
	assert(res == SQLITE_OK);
	res = sqlite3_step(pSTMT.get());
	assert(res == SQLITE_DONE);
	return sqlite3_last_insert_rowid(pDB);
}

auto CAppSettings::DBLoadBkmForFileID(sqlite3* pDB, std::int64_t i64FileID)->VecHexBkm {
	const auto sqlSelect = std::format(L"Select * FROM Bookmarks WHERE FileID = '{}'", i64FileID);
	uptr_stmt pSTMT;
	auto res = sqlite3_prepare16_v2(pDB, sqlSelect.data(), -1, std::out_ptr(pSTMT), nullptr);
	assert(res == SQLITE_OK);

	VecHexBkm vecBkm;
	while (sqlite3_step(pSTMT.get()) == SQLITE_ROW) {
		HEXCTRL::VecHexSpan vecSpan;
		const std::wstring_view wsvVecSpan = reinterpret_cast<const wchar_t*>(sqlite3_column_text16(pSTMT.get(), 1)); //VecHexSpan.
		std::uint64_t ullOffset { };
		for (const auto [index, digits] : wsvVecSpan | std::views::split(L',') | std::views::enumerate) {
			const auto ullCurr = stn::StrToUInt64(std::wstring_view { digits }).value_or(0ULL);
			if (index % 2 == 1) {
				vecSpan.emplace_back(HEXCTRL::HEXSPAN { .ullOffset { ullOffset }, .ullSize { ullCurr } });
			}
			else {
				ullOffset = ullCurr;
			}
		}

		const auto pwszDesc = reinterpret_cast<const wchar_t*>(sqlite3_column_text16(pSTMT.get(), 2)); //Desc.
		const std::uint64_t u64Clr = sqlite3_column_int64(pSTMT.get(), 3);
		const HEXCTRL::HEXCOLOR clr { .clrBk { static_cast<DWORD>((u64Clr >> 32) & 0xFFFFFFFFU) },
			.clrText { static_cast<DWORD>(u64Clr & 0xFFFFFFFFU) } };
		vecBkm.emplace_back(HEXCTRL::HEXBKM { .vecSpan { std::move(vecSpan) }, .wstrDesc { pwszDesc }, .stClr { clr } });
	}

	return vecBkm;
}

void CAppSettings::DBLoadGeneralAndPanesSettings(sqlite3* pDB, GENERALSETTINGS& gSett, std::vector<PANESETTINGS>& vecPanes) {
	using FnSetter = std::function<void(sqlite3_stmt*)>;
	const std::unordered_map<std::wstring_view, FnSetter> mapSetters {
		{ L"PanesSettings", [&](sqlite3_stmt* s) {
			const auto pBlob = sqlite3_column_blob(s, 1);
			const auto cbBlob = static_cast<std::size_t>(sqlite3_column_bytes(s, 1));
			if (pBlob != nullptr && cbBlob > 0 && cbBlob % sizeof(PANESETTINGS) == 0) {
				const auto uCount = cbBlob / sizeof(PANESETTINGS);
				const auto pLoaded = static_cast<const PANESETTINGS*>(pBlob);
				for (std::size_t i = 0; i < uCount; ++i) {
					if (const auto it = std::ranges::find_if(vecPanes, [id = pLoaded[i].u32PaneID](const PANESETTINGS& ps) {
						return ps.u32PaneID == id; }); it != vecPanes.end()) {
						*it = pLoaded[i];
					}
				}
			}
		} },
		{ L"GeneralInstances", [&](sqlite3_stmt* s) { gSett.fMultipleInst = sqlite3_column_int(s, 1) != 0; } },
		{ L"GeneralRFLSize", [&](sqlite3_stmt* s) { gSett.dwRFLSize = static_cast<DWORD>(sqlite3_column_int(s, 1)); } },
		{ L"GeneralStartup", [&](sqlite3_stmt* s) { gSett.eOnStartup = static_cast<EOnStartup>(sqlite3_column_int(s, 1)); } },
		{ L"GeneralWindowsMenu", [&](sqlite3_stmt* s) { gSett.fWindowsMenu = sqlite3_column_int(s, 1) != 0; } },
		{ L"GeneralDataAccessMode", [&](sqlite3_stmt* s) {
			const auto dwVal = static_cast<DWORD>(sqlite3_column_int(s, 1));
			gSett.stDAC = (std::min)(dwVal, static_cast<DWORD>(ut::EDataAccessMode::ACCESS_RWINPLACE));
		} },
		{ L"GeneralDataIOMode", [&](sqlite3_stmt* s) {
			const auto eVal = static_cast<ut::EDataIOMode>(sqlite3_column_int(s, 1));
			gSett.eDataIOMode = (std::min)(eVal, ut::EDataIOMode::DATA_IOIMMEDIATE);
		} },
		{ L"MainWndPlacement", [&](sqlite3_stmt* s) {
			const auto pBlob = sqlite3_column_blob(s, 1);
			const auto cbBlob = static_cast<std::size_t>(sqlite3_column_bytes(s, 1));
			if (pBlob != nullptr && cbBlob == sizeof(WINDOWPLACEMENT)) {
				std::memcpy(&gSett.MainWndPlacement, pBlob, sizeof(WINDOWPLACEMENT));
				gSett.MainWndPlacement.length = sizeof(WINDOWPLACEMENT);
			}
		} }
	};

	const auto sqlSelect = L"SELECT Name, Data FROM SettingsGeneral;";
	uptr_stmt pSTMT;
	const auto res = sqlite3_prepare16_v2(pDB, sqlSelect, -1, std::out_ptr(pSTMT), nullptr);
	assert(res == SQLITE_OK);

	while (sqlite3_step(pSTMT.get()) == SQLITE_ROW) {
		const auto pwszName = reinterpret_cast<const wchar_t*>(sqlite3_column_text16(pSTMT.get(), 0));
		if (pwszName != nullptr) {
			if (const auto it = mapSetters.find(pwszName); it != mapSetters.end()) {
				it->second(pSTMT.get());
			}
		}
	}
}

void CAppSettings::DBLoadHexCtrlSettings(sqlite3* pDB, HEXCTRLSETTINGS& hSett) {
	using FnSetter = std::function<void(sqlite3_stmt*)>;
	auto& lf = hSett.LogFont;
	auto& clrs = hSett.HexColors;

	const std::unordered_map<std::wstring_view, FnSetter> mapSetters {
		{ L"HexCtrlCapacity", [&](sqlite3_stmt* s) { hSett.dwCapacity = static_cast<DWORD>(sqlite3_column_int(s, 1)); } },
		{ L"HexCtrlGroupSize", [&](sqlite3_stmt* s) { hSett.dwGroupSize = static_cast<DWORD>(sqlite3_column_int(s, 1)); } },
		{ L"HexCtrlPageSize", [&](sqlite3_stmt* s) { hSett.dwPageSize = static_cast<DWORD>(sqlite3_column_int(s, 1)); } },
		{ L"HexCtrlUnprintable", [&](sqlite3_stmt* s) { hSett.wchUnprintable = static_cast<wchar_t>(sqlite3_column_int(s, 1)); } },
		{ L"HexCtrlDateSepar", [&](sqlite3_stmt* s) { hSett.wchDateSepar = static_cast<wchar_t>(sqlite3_column_int(s, 1)); } },
		{ L"HexCtrlDateFormat", [&](sqlite3_stmt* s) { hSett.dwDateFormat = static_cast<DWORD>(sqlite3_column_int(s, 1)); } },
		{ L"HexCtrlIsScrollLines", [&](sqlite3_stmt* s) { hSett.fScrollLines = sqlite3_column_int(s, 1) != 0; } },
		{ L"HexCtrlScrollSize", [&](sqlite3_stmt* s) {
			const auto dwBits = static_cast<DWORD>(sqlite3_column_int(s, 1));
			hSett.flScrollRatio = std::bit_cast<float>(dwBits);
		} },
		{ L"HexCtrlIsInfoBar", [&](sqlite3_stmt* s) { hSett.fInfoBar = sqlite3_column_int(s, 1) != 0; } },
		{ L"HexCtrlIsOffsetHex", [&](sqlite3_stmt* s) { hSett.fOffsetHex = sqlite3_column_int(s, 1) != 0; } },
		{ L"HexCtrlIsHexCharsCaseUpper", [&](sqlite3_stmt* s) { hSett.fHexCharsCaseUpper = sqlite3_column_int(s, 1) != 0; } },
		{ L"HexCtrlCharsExtraSpace", [&](sqlite3_stmt* s) { hSett.dwCharsExtraSpace = static_cast<DWORD>(sqlite3_column_int(s, 1)); } },
		{ L"HexCtrlFontFace", [&](sqlite3_stmt* s) {
			if (const auto pwszFace = reinterpret_cast<const wchar_t*>(sqlite3_column_text16(s, 1)); pwszFace != nullptr) {
				wcsncpy_s(lf.lfFaceName, pwszFace, _TRUNCATE);
			}
		} },
		{ L"HexCtrlFontHeight", [&](sqlite3_stmt* s) { lf.lfHeight = sqlite3_column_int(s, 1); } },
		{ L"HexCtrlFontWidth", [&](sqlite3_stmt* s) { lf.lfWidth = sqlite3_column_int(s, 1); } },
		{ L"HexCtrlFontWeight", [&](sqlite3_stmt* s) { lf.lfWeight = sqlite3_column_int(s, 1); } },
		{ L"HexCtrlFontItalic", [&](sqlite3_stmt* s) { lf.lfItalic = static_cast<BYTE>(sqlite3_column_int(s, 1)); } },
		{ L"HexCtrlFontUnderline", [&](sqlite3_stmt* s) { lf.lfUnderline = static_cast<BYTE>(sqlite3_column_int(s, 1)); } },
		{ L"HexCtrlFontStrikeout", [&](sqlite3_stmt* s) { lf.lfStrikeOut = static_cast<BYTE>(sqlite3_column_int(s, 1)); } },
		{ L"HexCtrlFontCharSet", [&](sqlite3_stmt* s) { lf.lfCharSet = static_cast<BYTE>(sqlite3_column_int(s, 1)); } },
		{ L"HexCtrlFontPitchAndFamily", [&](sqlite3_stmt* s) { lf.lfPitchAndFamily = static_cast<BYTE>(sqlite3_column_int(s, 1)); } },
		{ L"HexCtrlClrFontCaption", [&](sqlite3_stmt* s) { clrs.clrFontCaption = static_cast<DWORD>(sqlite3_column_int(s, 1)); } },
		{ L"HexCtrlClrFontHex", [&](sqlite3_stmt* s) { clrs.clrFontHex = static_cast<DWORD>(sqlite3_column_int(s, 1)); } },
		{ L"HexCtrlClrFontText", [&](sqlite3_stmt* s) { clrs.clrFontText = static_cast<DWORD>(sqlite3_column_int(s, 1)); } },
		{ L"HexCtrlClrFontOffset", [&](sqlite3_stmt* s) { clrs.clrFontOffset = static_cast<DWORD>(sqlite3_column_int(s, 1)); } },
		{ L"HexCtrlClrFontSel", [&](sqlite3_stmt* s) { clrs.clrFontSel = static_cast<DWORD>(sqlite3_column_int(s, 1)); } },
		{ L"HexCtrlClrFontDataInterp", [&](sqlite3_stmt* s) { clrs.clrFontDataInterp = static_cast<DWORD>(sqlite3_column_int(s, 1)); } },
		{ L"HexCtrlClrFontInfoParam", [&](sqlite3_stmt* s) { clrs.clrFontInfoParam = static_cast<DWORD>(sqlite3_column_int(s, 1)); } },
		{ L"HexCtrlClrFontInfoData", [&](sqlite3_stmt* s) { clrs.clrFontInfoData = static_cast<DWORD>(sqlite3_column_int(s, 1)); } },
		{ L"HexCtrlClrFontCaret", [&](sqlite3_stmt* s) { clrs.clrFontCaret = static_cast<DWORD>(sqlite3_column_int(s, 1)); } },
		{ L"HexCtrlClrFontBkm", [&](sqlite3_stmt* s) { clrs.clrFontBkm = static_cast<DWORD>(sqlite3_column_int(s, 1)); } },
		{ L"HexCtrlClrBk", [&](sqlite3_stmt* s) { clrs.clrBk = static_cast<DWORD>(sqlite3_column_int(s, 1)); } },
		{ L"HexCtrlClrBkHex", [&](sqlite3_stmt* s) { clrs.clrBkHex = static_cast<DWORD>(sqlite3_column_int(s, 1)); } },
		{ L"HexCtrlClrBkText", [&](sqlite3_stmt* s) { clrs.clrBkText = static_cast<DWORD>(sqlite3_column_int(s, 1)); } },
		{ L"HexCtrlClrBkOffset", [&](sqlite3_stmt* s) { clrs.clrBkOffset = static_cast<DWORD>(sqlite3_column_int(s, 1)); } },
		{ L"HexCtrlClrBkSel", [&](sqlite3_stmt* s) { clrs.clrBkSel = static_cast<DWORD>(sqlite3_column_int(s, 1)); } },
		{ L"HexCtrlClrBkDataInterp", [&](sqlite3_stmt* s) { clrs.clrBkDataInterp = static_cast<DWORD>(sqlite3_column_int(s, 1)); } },
		{ L"HexCtrlClrBkInfoBar", [&](sqlite3_stmt* s) { clrs.clrBkInfoBar = static_cast<DWORD>(sqlite3_column_int(s, 1)); } },
		{ L"HexCtrlClrBkCaret", [&](sqlite3_stmt* s) { clrs.clrBkCaret = static_cast<DWORD>(sqlite3_column_int(s, 1)); } },
		{ L"HexCtrlClrBkCaretSel", [&](sqlite3_stmt* s) { clrs.clrBkCaretSel = static_cast<DWORD>(sqlite3_column_int(s, 1)); } },
		{ L"HexCtrlClrBkBkm", [&](sqlite3_stmt* s) { clrs.clrBkBkm = static_cast<DWORD>(sqlite3_column_int(s, 1)); } },
		{ L"HexCtrlClrLinesMain", [&](sqlite3_stmt* s) { clrs.clrLinesMain = static_cast<DWORD>(sqlite3_column_int(s, 1)); } },
		{ L"HexCtrlClrLinesTempl", [&](sqlite3_stmt* s) { clrs.clrLinesTempl = static_cast<DWORD>(sqlite3_column_int(s, 1)); } },
		{ L"HexCtrlClrScrollBar", [&](sqlite3_stmt* s) { clrs.clrScrollBar = static_cast<DWORD>(sqlite3_column_int(s, 1)); } },
		{ L"HexCtrlClrScrollThumb", [&](sqlite3_stmt* s) { clrs.clrScrollThumb = static_cast<DWORD>(sqlite3_column_int(s, 1)); } },
		{ L"HexCtrlClrScrollArrow", [&](sqlite3_stmt* s) { clrs.clrScrollArrow = static_cast<DWORD>(sqlite3_column_int(s, 1)); } }
	};

	const auto sqlSelect = L"SELECT Name, Data FROM SettingsHexCtrl;";
	uptr_stmt pSTMT;
	auto res = sqlite3_prepare16_v2(pDB, sqlSelect, -1, std::out_ptr(pSTMT), nullptr);
	assert(res == SQLITE_OK);

	while (sqlite3_step(pSTMT.get()) == SQLITE_ROW) {
		const auto pwszName = reinterpret_cast<const wchar_t*>(sqlite3_column_text16(pSTMT.get(), 0));
		if (pwszName != nullptr) {
			if (const auto it = mapSetters.find(pwszName); it != mapSetters.end()) {
				it->second(pSTMT.get());
			}
		}
	}
}

auto CAppSettings::DBLoadLastOpenFiles(sqlite3* pDB)->VecDataOpen {
	const auto sqlSelect = L"Select * FROM LastOpenFiles";
	uptr_stmt pSTMT;
	auto res = sqlite3_prepare16_v2(pDB, sqlSelect, -1, std::out_ptr(pSTMT), nullptr);
	assert(res == SQLITE_OK);

	VecDataOpen vecDataOpen;
	while (sqlite3_step(pSTMT.get()) == SQLITE_ROW) {
		const auto pwszFilePath = reinterpret_cast<const wchar_t*>(sqlite3_column_text16(pSTMT.get(), 0)); //FilePath.
		const auto dwProcID = sqlite3_column_int(pSTMT.get(), 1);  //ProcID.
		const auto eOpenMode = sqlite3_column_int(pSTMT.get(), 2); //EOpenMode.
		vecDataOpen.emplace_back(ut::DATAOPEN { .wstrDataPath { pwszFilePath },
			.dwProcID { static_cast<DWORD>(dwProcID) }, .eOpenMode { static_cast<ut::EOpenMode>(eOpenMode) } });
	}

	return vecDataOpen;
}

auto CAppSettings::DBLoadTemplApliedForFileID(sqlite3* pDB, std::int64_t i64FileID)->HEXCTRL::VecHexTemplatesApplied {
	const auto sqlSelect = std::format(L"Select * FROM TemplatesApplied WHERE FileID = '{}'", i64FileID);
	uptr_stmt pSTMT;
	auto res = sqlite3_prepare16_v2(pDB, sqlSelect.data(), -1, std::out_ptr(pSTMT), nullptr);
	assert(res == SQLITE_OK);

	HEXCTRL::VecHexTemplatesApplied vecApplied;
	while (sqlite3_step(pSTMT.get()) == SQLITE_ROW) {
		const auto pwszTemplFile = reinterpret_cast<const wchar_t*>(sqlite3_column_text16(pSTMT.get(), 1)); //Template name.
		const auto u64Offset = static_cast<std::uint64_t>(sqlite3_column_int64(pSTMT.get(), 2)); //Offset.
		vecApplied.emplace_back(HEXCTRL::HEXTEMPLATEAPPLIED { .wstrFilePath { pwszTemplFile }, .u64Offset { u64Offset }, });
	}

	return vecApplied;
}

auto CAppSettings::DBOpenDB(const wchar_t* pwszPathDB)->uptr_sqlite {
	sqlite3* pDB { };
	auto res = sqlite3_open16(pwszPathDB, &pDB);
	assert(res == SQLITE_OK);
	if (pDB != nullptr) {
		sqlite3_exec(pDB, "PRAGMA journal_mode = WAL; PRAGMA synchronous = NORMAL;", nullptr, nullptr, nullptr);
	}

	return uptr_sqlite(pDB);
}

void CAppSettings::DBSaveBkmForFileID(sqlite3* pDB, std::int64_t i64FileID, HEXCTRL::SpanCHexBkm spnBkm) {
	//Remove all existing records for given FileID.
	const auto sqlDelete = std::format(L"DELETE FROM Bookmarks WHERE FileID = '{}'", i64FileID);
	uptr_stmt pSTMT;
	auto res = sqlite3_prepare16_v2(pDB, sqlDelete.data(), -1, std::out_ptr(pSTMT), nullptr);
	assert(res == SQLITE_OK);
	res = sqlite3_step(pSTMT.get());
	assert(res == SQLITE_DONE);

	for (const auto& bkm : spnBkm) {
		std::wstring wstrVecSpan;
		for (const auto& vecSpan : bkm.vecSpan) {
			wstrVecSpan += std::format(L"{},{},", vecSpan.ullOffset, vecSpan.ullSize);
		}

		//Combine two HEXCOLOR DWORDs into one std::uint64_t, for storing.
		const std::uint64_t u64Clr = static_cast<std::uint64_t>(bkm.stClr.clrBk) << 32 | bkm.stClr.clrText;
		const auto sqlInsert = std::format(L"INSERT INTO Bookmarks (FileID, VecSpan, Desc, HEXCOLOR)"
			L"VALUES ('{}','{}','{}','{}');", i64FileID, wstrVecSpan, bkm.wstrDesc, u64Clr);
		res = sqlite3_prepare16_v2(pDB, sqlInsert.data(), -1, std::out_ptr(pSTMT), nullptr);
		assert(res == SQLITE_OK);
		res = sqlite3_step(pSTMT.get());
		assert(res == SQLITE_DONE);
	}
}

void CAppSettings::DBSaveGeneralAndPanesSettings(sqlite3* pDB, const GENERALSETTINGS& gSett, std::span<const PANESETTINGS> spnPanes) {
	const auto sqlUpsert = L"INSERT INTO SettingsGeneral(Name, Data) VALUES(?1, ?2) "
		L"ON CONFLICT(Name) DO UPDATE SET Data = excluded.Data;";
	uptr_stmt pSTMT;
	const auto res = sqlite3_prepare16_v2(pDB, sqlUpsert, -1, std::out_ptr(pSTMT), nullptr);
	assert(res == SQLITE_OK);

	const auto lmbBindInt64 = [&](std::wstring_view wsvName, std::int64_t i64Val) {
		sqlite3_reset(pSTMT.get());
		sqlite3_bind_text16(pSTMT.get(), 1, wsvName.data(), static_cast<int>(wsvName.size() * sizeof(wchar_t)), SQLITE_STATIC);
		sqlite3_bind_int64(pSTMT.get(), 2, i64Val);
		const auto stepRes = sqlite3_step(pSTMT.get());
		assert(stepRes == SQLITE_DONE);
		};

	const auto lmbBindBlob = [&](std::wstring_view wsvName, const void* pData, int iSize) {
		sqlite3_reset(pSTMT.get());
		sqlite3_bind_text16(pSTMT.get(), 1, wsvName.data(), static_cast<int>(wsvName.size() * sizeof(wchar_t)), SQLITE_STATIC);
		sqlite3_bind_blob(pSTMT.get(), 2, pData, iSize, SQLITE_STATIC);
		const auto stepRes = sqlite3_step(pSTMT.get());
		assert(stepRes == SQLITE_DONE);
		};

	if (!spnPanes.empty()) {
		lmbBindBlob(L"PanesSettings", spnPanes.data(), static_cast<int>(spnPanes.size() * sizeof(PANESETTINGS)));
	}

	//General settings.
	lmbBindInt64(L"GeneralInstances", gSett.fMultipleInst ? 1 : 0);
	lmbBindInt64(L"GeneralRFLSize", gSett.dwRFLSize);
	lmbBindInt64(L"GeneralStartup", std::to_underlying(gSett.eOnStartup));
	lmbBindInt64(L"GeneralWindowsMenu", gSett.fWindowsMenu ? 1 : 0);
	lmbBindInt64(L"GeneralDataAccessMode", gSett.stDAC);
	lmbBindInt64(L"GeneralDataIOMode", std::to_underlying(gSett.eDataIOMode));

	if (gSett.MainWndPlacement.rcNormalPosition.right > gSett.MainWndPlacement.rcNormalPosition.left &&
		gSett.MainWndPlacement.rcNormalPosition.bottom > gSett.MainWndPlacement.rcNormalPosition.top) {
		lmbBindBlob(L"MainWndPlacement", &gSett.MainWndPlacement, sizeof(WINDOWPLACEMENT));
	}
}

void CAppSettings::DBSaveHexCtrlSettings(sqlite3* pDB, const HEXCTRLSETTINGS& hSett) {
	const auto sqlUpsert = L"INSERT INTO SettingsHexCtrl(Name, Data) VALUES(?1, ?2) "
		L"ON CONFLICT(Name) DO UPDATE SET Data = excluded.Data;";
	uptr_stmt pSTMT;
	auto res = sqlite3_prepare16_v2(pDB, sqlUpsert, -1, std::out_ptr(pSTMT), nullptr);
	assert(res == SQLITE_OK);

	const auto lmbBindInt64 = [&](std::wstring_view wsvName, std::int64_t i64Val) {
		sqlite3_reset(pSTMT.get());
		sqlite3_bind_text16(pSTMT.get(), 1, wsvName.data(), static_cast<int>(wsvName.size() * sizeof(wchar_t)), SQLITE_STATIC);
		sqlite3_bind_int64(pSTMT.get(), 2, i64Val);
		const auto stepRes = sqlite3_step(pSTMT.get());
		assert(stepRes == SQLITE_DONE);
		};

	//HexCtrl data.
	lmbBindInt64(L"HexCtrlCapacity", hSett.dwCapacity);
	lmbBindInt64(L"HexCtrlGroupSize", hSett.dwGroupSize);
	lmbBindInt64(L"HexCtrlPageSize", hSett.dwPageSize);
	lmbBindInt64(L"HexCtrlUnprintable", hSett.wchUnprintable);
	lmbBindInt64(L"HexCtrlDateFormat", hSett.dwDateFormat);
	lmbBindInt64(L"HexCtrlDateSepar", hSett.wchDateSepar);
	lmbBindInt64(L"HexCtrlIsScrollLines", hSett.fScrollLines ? 1 : 0);
	lmbBindInt64(L"HexCtrlScrollSize", std::bit_cast<DWORD>(hSett.flScrollRatio));
	lmbBindInt64(L"HexCtrlIsInfoBar", hSett.fInfoBar ? 1 : 0);
	lmbBindInt64(L"HexCtrlIsOffsetHex", hSett.fOffsetHex ? 1 : 0);
	lmbBindInt64(L"HexCtrlIsHexCharsCaseUpper", hSett.fHexCharsCaseUpper ? 1 : 0);
	lmbBindInt64(L"HexCtrlCharsExtraSpace", hSett.dwCharsExtraSpace);

	//HexCtrl font.
	const auto& lf = hSett.LogFont;
	const std::wstring_view wsvFace { lf.lfFaceName };
	sqlite3_reset(pSTMT.get());
	sqlite3_bind_text16(pSTMT.get(), 1, L"HexCtrlFontFace", -1, SQLITE_STATIC);
	sqlite3_bind_text16(pSTMT.get(), 2, wsvFace.data(), static_cast<int>(wsvFace.size() * sizeof(wchar_t)), SQLITE_STATIC);
	res = sqlite3_step(pSTMT.get());
	assert(res == SQLITE_DONE);

	lmbBindInt64(L"HexCtrlFontHeight", lf.lfHeight);
	lmbBindInt64(L"HexCtrlFontWidth", lf.lfWidth);
	lmbBindInt64(L"HexCtrlFontWeight", lf.lfWeight);
	lmbBindInt64(L"HexCtrlFontItalic", lf.lfItalic);
	lmbBindInt64(L"HexCtrlFontUnderline", lf.lfUnderline);
	lmbBindInt64(L"HexCtrlFontStrikeout", lf.lfStrikeOut);
	lmbBindInt64(L"HexCtrlFontCharSet", lf.lfCharSet);
	lmbBindInt64(L"HexCtrlFontPitchAndFamily", lf.lfPitchAndFamily);

	//HexCtrl colors.
	const auto& clrs = hSett.HexColors;
	lmbBindInt64(L"HexCtrlClrFontCaption", clrs.clrFontCaption);
	lmbBindInt64(L"HexCtrlClrFontHex", clrs.clrFontHex);
	lmbBindInt64(L"HexCtrlClrFontText", clrs.clrFontText);
	lmbBindInt64(L"HexCtrlClrFontOffset", clrs.clrFontOffset);
	lmbBindInt64(L"HexCtrlClrFontSel", clrs.clrFontSel);
	lmbBindInt64(L"HexCtrlClrFontDataInterp", clrs.clrFontDataInterp);
	lmbBindInt64(L"HexCtrlClrFontInfoParam", clrs.clrFontInfoParam);
	lmbBindInt64(L"HexCtrlClrFontInfoData", clrs.clrFontInfoData);
	lmbBindInt64(L"HexCtrlClrFontCaret", clrs.clrFontCaret);
	lmbBindInt64(L"HexCtrlClrFontBkm", clrs.clrFontBkm);
	lmbBindInt64(L"HexCtrlClrBk", clrs.clrBk);
	lmbBindInt64(L"HexCtrlClrBkHex", clrs.clrBkHex);
	lmbBindInt64(L"HexCtrlClrBkText", clrs.clrBkText);
	lmbBindInt64(L"HexCtrlClrBkOffset", clrs.clrBkOffset);
	lmbBindInt64(L"HexCtrlClrBkSel", clrs.clrBkSel);
	lmbBindInt64(L"HexCtrlClrBkDataInterp", clrs.clrBkDataInterp);
	lmbBindInt64(L"HexCtrlClrBkInfoBar", clrs.clrBkInfoBar);
	lmbBindInt64(L"HexCtrlClrBkCaret", clrs.clrBkCaret);
	lmbBindInt64(L"HexCtrlClrBkCaretSel", clrs.clrBkCaretSel);
	lmbBindInt64(L"HexCtrlClrBkBkm", clrs.clrBkBkm);
	lmbBindInt64(L"HexCtrlClrLinesMain", clrs.clrLinesMain);
	lmbBindInt64(L"HexCtrlClrLinesTempl", clrs.clrLinesTempl);
	lmbBindInt64(L"HexCtrlClrScrollBar", clrs.clrScrollBar);
	lmbBindInt64(L"HexCtrlClrScrollThumb", clrs.clrScrollThumb);
	lmbBindInt64(L"HexCtrlClrScrollArrow", clrs.clrScrollArrow);
}

void CAppSettings::DBSaveLastOpenFiles(sqlite3* pDB, SpnDataOpen spnDataOpen) {
	//Remove all from LastOpenFiles.
	const auto sqlDelete = L"DELETE FROM LastOpenFiles;";
	uptr_stmt pSTMT;
	auto res = sqlite3_prepare16_v2(pDB, sqlDelete, -1, std::out_ptr(pSTMT), nullptr);
	assert(res == SQLITE_OK);
	res = sqlite3_step(pSTMT.get());
	assert(res == SQLITE_DONE);

	//Save spnDataOpen to DB.
	for (const auto& data : spnDataOpen) {
		const auto sqlInsert = std::format(L"INSERT INTO LastOpenFiles (FilePath, ProcID, EOpenMode)"
			L"VALUES ('{}','{}','{}');", data.wstrDataPath, data.dwProcID, std::to_underlying(data.eOpenMode));
		res = sqlite3_prepare16_v2(pDB, sqlInsert.data(), -1, std::out_ptr(pSTMT), nullptr);
		assert(res == SQLITE_OK);
		res = sqlite3_step(pSTMT.get());
		assert(res == SQLITE_DONE);
	}
}

void CAppSettings::DBSaveTemplAppliedForFileID(sqlite3* pDB, std::int64_t i64FileID, const HEXCTRL::VecHexTemplatesApplied& vecApplied) {
	//Remove all existing records for given FileID.
	const auto sqlDelete = std::format(L"DELETE FROM TemplatesApplied WHERE FileID = '{}'", i64FileID);
	uptr_stmt pSTMT;
	auto res = sqlite3_prepare16_v2(pDB, sqlDelete.data(), -1, std::out_ptr(pSTMT), nullptr);
	assert(res == SQLITE_OK);
	res = sqlite3_step(pSTMT.get());
	assert(res == SQLITE_DONE);

	for (const auto& applied : vecApplied) {
		const auto sqlInsert = std::format(L"INSERT INTO TemplatesApplied (FileID, TemplateFile, Offset)"
			L"VALUES ('{}','{}','{}');", i64FileID, applied.wstrFilePath, applied.u64Offset);
		res = sqlite3_prepare16_v2(pDB, sqlInsert.data(), -1, std::out_ptr(pSTMT), nullptr);
		assert(res == SQLITE_OK);
		res = sqlite3_step(pSTMT.get());
		assert(res == SQLITE_DONE);
	}
}