/*******************************************************************************
* Copyright © 2023-present Jovibor https://github.com/jovibor/                 *
* Hexer is a Hexadecimal Editor for Windows platform.                          *
* Official git repository: https://github.com/jovibor/Hexer/                   *
* This software is available under "The Hexer License", see the LICENSE file.  *
*******************************************************************************/
#include "stdafx.h"
#include "resource.h"
#include "CHexerApp.h"
#include "CMainFrame.h"
#include "CChildFrame.h"
#include "CHexerDoc.h"
#include "CHexerView.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

IMPLEMENT_DYNAMIC(CMainFrame, CMDIFrameWndEx)

BEGIN_MESSAGE_MAP(CMainFrame, CMDIFrameWndEx)
	ON_COMMAND(IDM_TOOLBAR_CUSTOMIZE, &CMainFrame::OnViewCustomize)
	ON_COMMAND(IDM_FILE_RFL_CLEARLIST, &CMainFrame::OnFileRFClearList)
	ON_COMMAND_RANGE(IDM_VIEW_DATAINFO, IDM_VIEW_LOGGER, &CMainFrame::OnViewRangePanes)
	ON_MESSAGE(ut::WM_APP_SETTINGS_CHANGED, &CMainFrame::OnAppSettingsChanged)
	ON_MESSAGE(ut::WM_ADD_LOG_ENTRY, &CMainFrame::OnAddLogEntry)
	ON_MESSAGE(WM_DPICHANGED, &CMainFrame::OnDPIChanged)
	ON_REGISTERED_MESSAGE(AFX_WM_ON_GET_TAB_TOOLTIP, &CMainFrame::OnGetTabTooltip)
	ON_UPDATE_COMMAND_UI(IDM_FILE_RFL_CLEARLIST, &CMainFrame::OnUpdateFileRFClearList)
	ON_UPDATE_COMMAND_UI_RANGE(IDM_VIEW_DATAINFO, IDM_VIEW_LOGGER, &CMainFrame::OnUpdateRangePanes)
	ON_WM_CLOSE()
	ON_WM_COPYDATA()
	ON_WM_CREATE()
	ON_WM_SYSCOMMAND()
END_MESSAGE_MAP()

void CMainFrame::AddLogEntry(const ut::Log::LOGINFO& stData) {
	m_dlgLogInfo.AddLogEntry(stData);
}

int& CMainFrame::GetChildFramesCount() {
	return m_iChildFrames;
}

bool CMainFrame::IsAppClosing()const {
	return m_fClosing;
}

bool CMainFrame::IsPaneActive(UINT u32PaneID) {
	const auto pPane = GetPtrFromPaneID(u32PaneID);
	return pPane != nullptr && ::IsWindow(pPane->m_hWnd) && pPane->IsPaneVisible();
}

bool CMainFrame::IsPaneVisible(UINT u32PaneID) {
	const auto pPane = GetPtrFromPaneID(u32PaneID);
	return pPane != nullptr && ::IsWindow(pPane->m_hWnd) && pPane->IsVisible();
}

void CMainFrame::OnChildFrameActivate() {
	if (IsAppClosing() || !HasChildFrame())
		return;

	//The ON_REGISTERED_MESSAGE(AFX_WM_CHANGE_ACTIVE_TAB,...) message does in fact work,
	//but this message is generated for ANY tab that is being activated in ANY tab-control,
	//not only in the main CMainFrame tab-control. 
	//Docking Panes that are combined in a tab group also send this message to the CMainFrame window.

	//Setting Panes' HWND according to the current active ChildFrame.
	for (auto u32PaneID : CAppSettings::GetPaneIDs()) {
		if (IsPaneVisible(u32PaneID)) {
			ShowPane(u32PaneID, true, IsPaneActive(u32PaneID));
		}
	}
}

void CMainFrame::OnChildFrameCloseLast() {
	if (IsAppClosing()) {
		return;
	}

	SavePanesSettings();   //It's called either here or in the OnClose.
	SaveHexCtrlSettings(); //It's called either here or in the OnClose.
	HideAllPanes();        //To disable panes from showing at the next app's launch.
}

void CMainFrame::OnChildFrameDisactivate() {
	//Nothing to implement yet.
}

void CMainFrame::OnChildFrameOpenFirst() {
	if (IsAppClosing()) {
		return;
	}

	UINT uActivePaneID { };
	for (const auto id : CAppSettings::GetPaneIDs()) {
		if (const auto pPS = theApp.GetAppSettings().GetPaneSettings(id); pPS != nullptr && pPS->fVisible) {
			ShowPane(id, true, false);
			if (pPS->fActive) {
				uActivePaneID = id;
			}
		}
	}

	if (uActivePaneID != 0) {
		ShowPane(uActivePaneID, true, true);
	}
}

void CMainFrame::ShowPane(UINT u32PaneID, bool fShow, bool fActivate) {
	const auto pPane = GetPtrFromPaneID(u32PaneID);
	if (pPane == nullptr)
		return;

	if (fShow) {
		if (!EnsurePaneCreated(u32PaneID))
			return;

		if (const auto hWndForPane = GetHWNDForPane(u32PaneID); hWndForPane != nullptr) {
			if (const auto hWndCurr = pPane->GetNestedHWND(); hWndForPane != hWndCurr) {
				pPane->SetNestedHWND(hWndForPane);
			}
		}

		if (u32PaneID == IDC_PANE_DATAINFO) {
			UpdatePaneFileInfo();
		}
	}
	else if (!::IsWindow(pPane->m_hWnd)) {
		return;
	}

	pPane->ShowPane(fShow, FALSE, fActivate);
}

void CMainFrame::UpdatePaneFileInfo() {
	if (const auto pHex = GetHexerView(); pHex != nullptr) {
		m_dlgDataInfo.SetDataInfo(pHex->GetDataInfo());
	}
}


//Private methods.

bool CMainFrame::EnsurePaneCreated(UINT u32PaneID) {
	const auto pPane = GetPtrFromPaneID(u32PaneID);
	if (pPane == nullptr) {
		return false;
	}

	if (::IsWindow(pPane->m_hWnd)) {
		return true;
	}

	SIZE sizeDefault { };
	DWORD dwDockAlign { };
	std::initializer_list<UINT> arrPeers;

	switch (u32PaneID) {
	case IDC_PANE_DATAINFO:
	case IDC_PANE_BKMMGR:
	case IDC_PANE_DATAINTERP:
		sizeDefault = { 200, 400 };
		dwDockAlign = CBRS_RIGHT;
		arrPeers = { IDC_PANE_DATAINFO, IDC_PANE_BKMMGR, IDC_PANE_DATAINTERP };
		break;
	case IDC_PANE_TEMPLMGR:
	case IDC_PANE_LOGGER:
		sizeDefault = { 400, 200 };
		dwDockAlign = CBRS_BOTTOM;
		arrPeers = { IDC_PANE_TEMPLMGR, IDC_PANE_LOGGER };
		break;
	default:
		return false;
	}

	const auto pPS = theApp.GetAppSettings().GetPaneSettings(u32PaneID);
	const CRect rcSaved = pPS != nullptr ? CRect(pPS->rc) : CRect();
	const auto fFloating = pPS != nullptr && pPS->fFloating;

	const CRect rcInit(0, 0,
		rcSaved.Width() > 0 ? rcSaved.Width() : sizeDefault.cx,
		rcSaved.Height() > 0 ? rcSaved.Height() : sizeDefault.cy);

	CStringW wstrTitle;
	wstrTitle.LoadStringW(u32PaneID);
	if (!pPane->Create(wstrTitle, this, rcInit, TRUE, u32PaneID,
		WS_CHILD | WS_CLIPSIBLINGS | WS_CLIPCHILDREN | dwDockAlign | CBRS_FLOAT_MULTI)) {
		return false;
	}

	pPane->EnableDocking(CBRS_ALIGN_ANY);

	if (fFloating && !rcSaved.IsRectEmpty()) {
		CRect rcFloat = rcSaved;
		if (::MonitorFromRect(&rcFloat, MONITOR_DEFAULTTONULL) == nullptr) {
			rcFloat.MoveToXY(100, 100);
		}
		pPane->FloatPane(rcFloat, DM_SHOW, false);
	}
	else {
		CHexerDockablePane* pAnchorPane = nullptr;
		for (const auto uPeerID : arrPeers) {
			if (uPeerID == u32PaneID) {
				continue;
			}
			if (const auto pPeer = GetPtrFromPaneID(uPeerID); pPeer != nullptr && ::IsWindow(pPeer->m_hWnd)) {
				if (!pPeer->IsFloating()) {
					pAnchorPane = pPeer;
					break;
				}
			}
		}

		if (pAnchorPane != nullptr) {
			CDockablePane* pTabbedBar = nullptr;
			pPane->AttachToTabWnd(pAnchorPane, DM_SHOW, FALSE, &pTabbedBar);
		}
		else {
			DockPane(pPane);
		}
	}

	UpdateMDITabbedBarsIcons();

	return true;
}

auto CMainFrame::GetDlgDataBkmMgr()->std::uint64_t {
	using enum HEXCTRL::EHexWnd;
	using enum HEXCTRL::EHexDlgItem;

	const auto pHex = GetHexCtrl();
	if (pHex->GetWndHandle(DLG_BKMMGR, false) == nullptr)
		return { };

	std::uint64_t ullData { };
	const auto hWndHex = pHex->GetDlgItemHandle(BKMMGR_CHK_HEX);
	const auto pBtnHex = static_cast<CButton*>(CWnd::FromHandle(hWndHex));
	if (pBtnHex->GetCheck()) {
		ullData |= ut::HEXCTRL_FLAG_BKMMGR_HEX;
	}

	const auto hWndTT = pHex->GetDlgItemHandle(BKMMGR_CHK_TT);
	const auto pBtnTT = static_cast<CButton*>(CWnd::FromHandle(hWndTT));
	if (pBtnTT->GetCheck()) {
		ullData |= ut::HEXCTRL_FLAG_BKMMGR_TT;
	}

	return ullData;
}

auto CMainFrame::GetDlgDataDataInterp()->std::uint64_t {
	using enum HEXCTRL::EHexWnd;
	using enum HEXCTRL::EHexDlgItem;

	const auto pHex = GetHexCtrl();
	if (pHex->GetWndHandle(DLG_DATAINTERP, false) == nullptr)
		return { };

	std::uint64_t ullData { };

	const auto hWndHex = pHex->GetDlgItemHandle(DATAINTERP_CHK_HEX);
	const auto pBtnHex = static_cast<CButton*>(CWnd::FromHandle(hWndHex));
	if (pBtnHex->GetCheck()) {
		ullData |= ut::HEXCTRL_FLAG_DATAINTERP_HEX;
	}

	const auto hWndBE = pHex->GetDlgItemHandle(DATAINTERP_CHK_BE);
	const auto pBtnBE = static_cast<CButton*>(CWnd::FromHandle(hWndBE));
	if (pBtnBE->GetCheck()) {
		ullData |= ut::HEXCTRL_FLAG_DATAINTERP_BE;
	}

	return ullData;
}

auto CMainFrame::GetDlgDataModify()->std::uint64_t {
	return { };
}

auto CMainFrame::GetDlgDataSearch()->std::uint64_t {
	return { };
}

auto CMainFrame::GetDlgDataTemplMgr()->std::uint64_t {
	using enum HEXCTRL::EHexWnd;
	using enum HEXCTRL::EHexDlgItem;

	const auto pHex = GetHexCtrl();
	if (pHex->GetWndHandle(DLG_TEMPLMGR, false) == nullptr)
		return { };

	std::uint64_t ullData { };

	const auto hWndMin = pHex->GetDlgItemHandle(TEMPLMGR_CHK_MIN);
	const auto pBtnMin = static_cast<CButton*>(CWnd::FromHandle(hWndMin));
	if (pBtnMin->GetCheck()) {
		ullData |= ut::HEXCTRL_FLAG_TEMPLMGR_MIN;
	}

	const auto hWndHex = pHex->GetDlgItemHandle(TEMPLMGR_CHK_HEX);
	const auto pBtnHex = static_cast<CButton*>(CWnd::FromHandle(hWndHex));
	if (pBtnHex->GetCheck()) {
		ullData |= ut::HEXCTRL_FLAG_TEMPLMGR_HEX;
	}

	const auto hWndTT = pHex->GetDlgItemHandle(TEMPLMGR_CHK_TT);
	const auto pBtnTT = static_cast<CButton*>(CWnd::FromHandle(hWndTT));
	if (pBtnTT->GetCheck()) {
		ullData |= ut::HEXCTRL_FLAG_TEMPLMGR_TT;
	}

	const auto hWndHgl = pHex->GetDlgItemHandle(TEMPLMGR_CHK_HGL);
	const auto pBtnHgl = static_cast<CButton*>(CWnd::FromHandle(hWndHgl));
	if (pBtnHgl->GetCheck()) {
		ullData |= ut::HEXCTRL_FLAG_TEMPLMGR_HGL;
	}

	const auto hWndSwap = pHex->GetDlgItemHandle(TEMPLMGR_CHK_SWAP);
	const auto pBtnSwap = static_cast<CButton*>(CWnd::FromHandle(hWndSwap));
	if (pBtnSwap->GetCheck()) {
		ullData |= ut::HEXCTRL_FLAG_TEMPLMGR_SWAP;
	}

	return ullData;
}

auto CMainFrame::GetHexCtrl()->HEXCTRL::IHexCtrl* {
	if (const auto pView = GetHexerView(); pView != nullptr) {
		return pView->GetHexCtrl();
	}

	return { };
}

auto CMainFrame::GetHexCtrlDlgData(HEXCTRL::EHexWnd eWnd)->std::uint64_t {
	using enum HEXCTRL::EHexWnd;
	switch (eWnd) {
	case DLG_BKMMGR:
		return GetDlgDataBkmMgr();
	case DLG_DATAINTERP:
		return GetDlgDataDataInterp();
	case DLG_MODIFY:
		return GetDlgDataModify();
	case DLG_SEARCH:
		return GetDlgDataSearch();
	case DLG_TEMPLMGR:
		return GetDlgDataTemplMgr();
	default:
		return { };
	}
}

auto CMainFrame::GetHexerView()->CHexerView* {
	//If the MDI frame window has no active document, the implicit "this" pointer will be returned.
	//https://docs.microsoft.com/en-us/cpp/mfc/reference/cframewnd-class?view=msvc-160#getactiveframe
	if (const auto pFrame = GetActiveFrame(); pFrame != nullptr && pFrame != this) {
		return static_cast<CChildFrame*>(pFrame)->GetHexerView();
	}

	return { };
}

auto CMainFrame::GetHWNDForPane(UINT u32PaneID)->HWND {
	switch (u32PaneID) {
	case IDC_PANE_DATAINFO:
		if (!IsWindow(m_dlgDataInfo)) {
			m_dlgDataInfo.Create(IDD_DATAINFO, this);
		}
		return m_dlgDataInfo;
	case IDC_PANE_LOGGER:
		if (!IsWindow(m_dlgLogInfo)) {
			m_dlgLogInfo.Create(IDD_LOGGER, this);
		}
		return m_dlgLogInfo;
	default: //HWND for HexCtrl's Panes.
		if (const auto pView = GetHexerView(); pView != nullptr) {
			return pView->GetHWNDForPane(u32PaneID);
		}
	}

	return { };
}

auto CMainFrame::GetPanesMap()->const std::unordered_map<UINT, CHexerDockablePane*>& {
	//PaneID <-> CHexerDockablePane* correspondence.
	static const std::unordered_map<UINT, CHexerDockablePane*> umapPanes {
		{ IDC_PANE_DATAINFO, &m_paneDataInfo }, { IDC_PANE_BKMMGR, &m_paneBkmMgr },
		{ IDC_PANE_DATAINTERP, &m_paneDataInterp }, { IDC_PANE_TEMPLMGR, &m_paneTemplMgr },
		{ IDC_PANE_LOGGER, &m_paneLogInfo }
	};

	return umapPanes;
}

auto CMainFrame::GetPtrFromPaneID(UINT u32PaneID)->CHexerDockablePane* {
	if (GetPanesMap().contains(u32PaneID)) {
		return GetPanesMap().at(u32PaneID);
	}

	return { };
}

bool CMainFrame::HasChildFrame() {
	return GetChildFramesCount() > 0;
}

void CMainFrame::HideAllPanes() {
	for (const auto [uKey, pPane] : GetPanesMap()) {
		if (::IsWindow(pPane->m_hWnd)) {
			pPane->ShowPane(FALSE, FALSE, FALSE);
		}
	}
}

BOOL CMainFrame::LoadFrame(UINT nIDResource, DWORD dwDefaultStyle, CWnd* pParentWnd, CCreateContext* pContext) {
	if (!CMDIFrameWndEx::LoadFrame(nIDResource, dwDefaultStyle, pParentWnd, pContext)) {
		return FALSE;
	}

	UpdateIconsForDPI();
	return TRUE;
}

auto CMainFrame::OnAddLogEntry(WPARAM /*wParam*/, LPARAM lParam)->LRESULT {
	AddLogEntry(*reinterpret_cast<ut::Log::LOGINFO*>(lParam));
	return S_OK;
}

auto CMainFrame::OnAppSettingsChanged(WPARAM /*wParam*/, LPARAM /*lParam*/)->LRESULT {
	theApp.NotifyTabsOnSettingsChange();
	UpdatePaneFileInfo();
	return S_OK;
}

bool CMainFrame::OnBeforeClose() {
	auto posTempl = theApp.GetFirstDocTemplatePosition();
	while (posTempl != nullptr) {
		const auto pDocTempl = theApp.GetNextDocTemplate(posTempl);
		auto posDoc = pDocTempl->GetFirstDocPosition();
		while (posDoc != nullptr) {
			const auto pDoc = pDocTempl->GetNextDoc(posDoc);
			auto posView = pDoc->GetFirstViewPosition();
			while (posView != nullptr) {
				const auto pView = static_cast<CHexerView*>(pDoc->GetNextView(posView));
				if (!pView->OnBeforeClose()) {
					return false;
				}
			}
		}
	}

	return true;
}

BOOL CMainFrame::OnCopyData(CWnd* pWnd, COPYDATASTRUCT* pCDS) {
	if (pCDS->dwData == 1) {
		theApp.OpenDocumentCustom(reinterpret_cast<LPCWSTR>(pCDS->lpData), false);
	}

	return CMDIFrameWndEx::OnCopyData(pWnd, pCDS);
}

void CMainFrame::OnClose() {
	if (!OnBeforeClose()) {
		return;
	}

	m_fClosing = true;
	if (HasChildFrame()) {
		SavePanesSettings();   //It's called either here or in the OnChildFrameCloseLast.
		SaveHexCtrlSettings(); //It's called either here or in the OnChildFrameCloseLast.
	}
	HideAllPanes();

	//Capture main window placement before closing.
	WINDOWPLACEMENT wp { .length { sizeof(WINDOWPLACEMENT) } };
	if (GetWindowPlacement(&wp)) {
		if (wp.showCmd == SW_SHOWMINIMIZED) {
			wp.showCmd = SW_SHOWNORMAL;
		}
		theApp.GetAppSettings().GetGeneralSettings().MainWndPlacement = wp;
	}

	//Last Open Files.
	std::vector<ut::DATAOPEN> vecData;
	auto posDocTempl = theApp.GetFirstDocTemplatePosition();
	while (posDocTempl != nullptr) {
		const auto pDocTempl = theApp.GetNextDocTemplate(posDocTempl);
		auto posDoc = pDocTempl->GetFirstDocPosition();
		while (posDoc != nullptr) {
			const auto& data = static_cast<CHexerDoc*>(pDocTempl->GetNextDoc(posDoc))->GetDataOpen();
			vecData.emplace_back(data);
		}
	}

	theApp.GetAppSettings().SaveLastOpenFiles(vecData);

	CMDIFrameWndEx::OnClose();
}

BOOL CMainFrame::OnCloseDockingPane(CDockablePane* pPane) {
	//When pane is closing by mouse click we save pane's data to the settings.
	CStringW wstrPane;
	pPane->GetWindowTextW(wstrPane);

	CStringW wstrRes;
	for (auto u32PaneID : CAppSettings::GetPaneIDs()) {
		if (wstrRes.LoadStringW(u32PaneID); wstrRes == wstrPane) { //Cycling through all pane's names.
			SavePaneData(u32PaneID);
			break;
		}
	}

	return CMDIFrameWndEx::OnCloseDockingPane(pPane);
}

auto CMainFrame::OnCreate(LPCREATESTRUCT lpcs)->int {
	if (CMDIFrameWndEx::OnCreate(lpcs) == -1) {
		return -1;
	}

	CMFCVisualManager::SetDefaultManager(RUNTIME_CLASS(CMFCVisualManagerVS2008));

	CMDITabInfo mdiTabParams { };
	mdiTabParams.m_style = CMFCTabCtrl::STYLE_3D_ONENOTE;
	mdiTabParams.m_bActiveTabCloseButton = TRUE;
	mdiTabParams.m_bTabIcons = TRUE;
	mdiTabParams.m_bAutoColor = FALSE;
	mdiTabParams.m_bDocumentMenu = FALSE;
	mdiTabParams.m_bFlatFrame = TRUE;
	mdiTabParams.m_bEnableTabSwap = TRUE;
	mdiTabParams.m_nTabBorderSize = 0;
	mdiTabParams.m_bTabCustomTooltips = TRUE;
	EnableMDITabbedGroups(TRUE, mdiTabParams);
	EnableDocking(CBRS_ALIGN_ANY);
	CPaneDivider::m_pSliderRTC = RUNTIME_CLASS(CHexerPaneDivider);

	CMFCToolBar::m_bDontScaleImages = TRUE;
	m_wndToolBar.CreateEx(this, TBSTYLE_FLAT,
		WS_CHILD | WS_VISIBLE | CBRS_TOP | CBRS_GRIPPER | CBRS_TOOLTIPS | CBRS_FLYBY | CBRS_SIZE_DYNAMIC);
	m_wndToolBar.LoadToolBar(IDR_TOOLBAR_MAIN);
	m_wndToolBar.SetWindowTextW(L"Standard");
	m_wndToolBar.EnableCustomizeButton(TRUE, IDM_TOOLBAR_CUSTOMIZE, L"Customize...");
	m_wndToolBar.EnableDocking(CBRS_ALIGN_ANY);
	DockPane(&m_wndToolBar);
	UpdateIconsForDPI();

	CDockingManager::SetDockingMode(DT_SMART);
	EnableAutoHidePanes(CBRS_ALIGN_ANY);

	CMFCToolBar::EnableQuickCustomization();
	ModifyStyle(0, FWS_PREFIXTITLE);

	return 0;
}

BOOL CMainFrame::OnCreateClient(LPCREATESTRUCT lpcs, CCreateContext* pContext) {
	//Default "MdiClient" class doesn't have CS_DBLCLKS flag set.
	//We acquire class info, unregister it, set the CS_DBLCLKS flag and then register again.
	//Now we will recieve WM_LBUTTONDBLCLK messages for m_hWndMDIClient window.
	WNDCLASSEXW wndClass { };
	if (!::GetClassInfoExW(AfxGetInstanceHandle(), L"MdiClient", &wndClass)) {
		MessageBoxW(L"GetClassInfoExW(MdiClient) failed");
		return FALSE;
	}

	UnregisterClassW(L"MdiClient", AfxGetInstanceHandle());
	wndClass.cbSize = sizeof(WNDCLASSEXW);
	wndClass.style |= CS_DBLCLKS;
	RegisterClassExW(&wndClass);

	if (CMDIFrameWndEx::OnCreateClient(lpcs, pContext) == FALSE)
		return FALSE;

	SetWindowSubclass(m_hWndMDIClient, MDIClientProc, 1, reinterpret_cast<DWORD_PTR>(this));

	return TRUE;
}

auto CMainFrame::OnDPIChanged(WPARAM /*wParam*/, LPARAM /*lParam*/)->LRESULT {
	const auto ret = Default();
	UpdateIconsForDPI();

	return ret;
}

BOOL CMainFrame::OnEraseMDIClientBackground(CDC* /*pDC*/) {
	return TRUE;
}

void CMainFrame::OnFileRFClearList() {
	theApp.GetAppSettings().RFLClearList();
}

auto CMainFrame::OnGetTabTooltip(WPARAM /*wParam*/, LPARAM lParam)->LRESULT {
	const auto pTTI = reinterpret_cast<CMFCTabToolTipInfo*>(lParam);
	ASSERT(pTTI != NULL);
	if (pTTI == nullptr)
		return 0;

	ASSERT_VALID(pTTI->m_pTabWnd);
	if (!pTTI->m_pTabWnd->IsMDITab())
		return 0;

	const auto pFrame = DYNAMIC_DOWNCAST(CChildFrame, pTTI->m_pTabWnd->GetTabWnd(pTTI->m_nTabIndex));
	if (pFrame == nullptr)
		return 0;

	pTTI->m_strText = pFrame->GetHexerView()->GetDataInfo().wsvFriendlyName.data();

	return 0;
}

void CMainFrame::OnSysCommand(UINT nID, LPARAM lParam) {
	static HWND hWndFocus { };
	if (nID == SC_MINIMIZE) {
		hWndFocus = ::GetFocus();
	}

	CMDIFrameWndEx::OnSysCommand(nID, lParam);

	if (nID == SC_RESTORE && hWndFocus != nullptr) {
		::SetFocus(hWndFocus);
	}
}

void CMainFrame::OnUpdateFileRFClearList(CCmdUI* pCmdUI) {
	pCmdUI->Enable(!theApp.GetAppSettings().RFLIsEmpty());
}

void CMainFrame::OnUpdateRangePanes(CCmdUI* pCmdUI) {
	pCmdUI->Enable(HasChildFrame());
	pCmdUI->SetCheck(HasChildFrame() ? IsPaneVisible(ut::GetPaneIDFromMenuID(pCmdUI->m_nID)) : FALSE);
}

void CMainFrame::OnViewCustomize() {
	const auto pDlgCust = new CMFCToolBarsCustomizeDialog(this, TRUE /* scan menus */);
	pDlgCust->EnableUserDefinedToolbars();
	pDlgCust->Create();
}

void CMainFrame::OnViewRangePanes(UINT uMenuID) {
	const auto u32PaneID = ut::GetPaneIDFromMenuID(uMenuID);
	const auto fVisible = IsPaneVisible(u32PaneID);
	ShowPane(u32PaneID, !fVisible, !fVisible);

	if (fVisible) { //If pane is closing then we save its data.
		SavePaneData(u32PaneID);
	}
}

BOOL CMainFrame::PreCreateWindow(CREATESTRUCT& cs) {
	CMDIFrameWndEx::PreCreateWindow(cs);

	//Replacing MFC internal Window Class Name with our own, to easily finding it in the CHexerApp::InitInstance.
	if (WNDCLASSEX wc { .cbSize { sizeof(WNDCLASSEX) } }; ::GetClassInfoExW(AfxGetInstanceHandle(),
		theApp.GetClassName(), &wc) == FALSE) { //Check that our class is not already registered.
		::GetClassInfoExW(AfxGetInstanceHandle(), cs.lpszClass, &wc); //Get class info of the MFC provided class name.
		wc.lpszClassName = theApp.GetClassName();
		wc.hIcon = static_cast<HICON>(LoadImageW(AfxGetInstanceHandle(),
			MAKEINTRESOURCEW(IDR_HEXER_FRAME), IMAGE_ICON, 0, 0, LR_DEFAULTSIZE | LR_SHARED));
		if (!::RegisterClassExW(&wc)) {
			_ASSERTE("RegisterClassExW failed");
			return FALSE;
		}
	}

	cs.lpszClass = theApp.GetClassName();
	return TRUE;
}

BOOL CMainFrame::PreTranslateMessage(MSG* pMsg) {
	//PreTranslateMessage doesn't work in CHexerView for no reason.
	//Messages for HexCtrl dialogs just do not reach it.
	if (const auto pHex = GetHexCtrl(); pHex != nullptr) {
		if (pHex->PreTranslateMsg(pMsg)) {
			return TRUE;
		}
	}

	switch (pMsg->message) {
	case WM_MBUTTONDOWN: //Closing tabs with the middle mouse button.
	{
		m_pWndMBtnCurrDown = nullptr;
		CPoint pt = pMsg->pt;
		const auto pWnd = WindowFromPoint(pt);
		if (pWnd == nullptr)
			break;

		const auto& tabGroups = GetMDITabGroups();
		if (tabGroups.GetCount() <= 0)
			break;

		auto pos = tabGroups.GetHeadPosition();
		while (pos != nullptr) {
			if (const auto pTabCtrl = DYNAMIC_DOWNCAST(CMFCTabCtrl, tabGroups.GetNext(pos)); pTabCtrl == pWnd) { //Click on TabCtrl.
				pTabCtrl->ScreenToClient(&pt);
				if (const auto iTab = pTabCtrl->GetTabFromPoint(pt); iTab != -1) {
					if (auto pWndTab = pTabCtrl->GetTabWnd(iTab); pWndTab != nullptr) {
						m_pWndMBtnCurrDown = pWndTab;
					}
					break;
				}
			}
		}
	}
	break;
	case WM_MBUTTONUP:
	{
		CPoint pt = pMsg->pt;
		auto pWnd = WindowFromPoint(pt);
		if (pWnd == nullptr)
			break;

		const auto& tabGroups = m_wndClientArea.GetMDITabGroups();
		if (tabGroups.GetCount() <= 0)
			break;

		auto pos = tabGroups.GetHeadPosition();
		while (pos != nullptr) {
			if (auto pTabCtrl = DYNAMIC_DOWNCAST(CMFCTabCtrl, tabGroups.GetNext(pos)); pTabCtrl == pWnd) //Click on TabCtrl.
			{
				pTabCtrl->ScreenToClient(&pt);
				if (const auto iTab = pTabCtrl->GetTabFromPoint(pt); iTab != -1) {
					if (const auto pTab = pTabCtrl->GetTabWnd(iTab); pTab != nullptr && pTab == m_pWndMBtnCurrDown) {
						pTab->SendMessageW(WM_CLOSE);
					}
				}
			}
		}
	}
	break;
	default:
		break;
	}

	return CMDIFrameWndEx::PreTranslateMessage(pMsg);
}

void CMainFrame::SaveHexCtrlSettings() {
	const auto pHexCtrl = GetHexCtrl();
	if (pHexCtrl == nullptr)
		return;

	auto& sett = theApp.GetAppSettings().GetHexCtrlSettings();
	sett.LogFont = pHexCtrl->GetFont();
	sett.dwCapacity = pHexCtrl->GetCapacity();
	sett.dwGroupSize = pHexCtrl->GetGroupSize();
	sett.dwPageSize = pHexCtrl->GetPageSize();
	sett.dwCharsExtraSpace = pHexCtrl->GetCharsExtraSpace();
	const auto [dwDateFormat, wchDateSepar] = pHexCtrl->GetDateInfo();
	sett.dwDateFormat = dwDateFormat;
	sett.wchDateSepar = wchDateSepar;
	sett.wchUnprintable = pHexCtrl->GetUnprintableChar();
	const auto [flRatio, fLines] = pHexCtrl->GetScrollRatio();
	sett.flScrollRatio = flRatio;
	sett.fScrollLines = fLines;
	sett.fInfoBar = pHexCtrl->HasInfoBar();
	sett.fOffsetHex = pHexCtrl->IsOffsetAsHex();
	sett.HexColors = pHexCtrl->GetColors();
}

void CMainFrame::SavePaneData(UINT u32PaneID) {
	if (const auto optDlg = ut::GetEHexWndFromPaneID(u32PaneID); optDlg) {
		if (const auto pPS = theApp.GetAppSettings().GetPaneSettings(u32PaneID); pPS != nullptr) {
			pPS->u64Data = GetHexCtrlDlgData(*optDlg);
		}
	}
}

void CMainFrame::SavePanesSettings() {
	auto& sett = theApp.GetAppSettings();
	for (const auto u32PaneID : CAppSettings::GetPaneIDs()) {
		const auto pPS = sett.GetPaneSettings(u32PaneID);
		if (pPS == nullptr) {
			continue;
		}

		pPS->fVisible = IsPaneVisible(u32PaneID);
		pPS->fActive = IsPaneActive(u32PaneID);
		if (const auto optDlg = ut::GetEHexWndFromPaneID(u32PaneID); optDlg) {
			pPS->u64Data = GetHexCtrlDlgData(*optDlg);
		}

		if (const auto pPane = GetPtrFromPaneID(u32PaneID); pPane != nullptr && ::IsWindow(pPane->m_hWnd)) {
			pPS->fFloating = pPane->IsFloating() != FALSE;
			CRect rcPane;
			if (pPS->fFloating) {
				if (const auto pMiniFrame = pPane->GetParentMiniFrame(); pMiniFrame != nullptr && ::IsWindow(pMiniFrame->m_hWnd)) {
					pMiniFrame->GetWindowRect(&rcPane);
				}
				else {
					pPane->GetWindowRect(&rcPane);
				}
			}
			else if (const auto pParentTab = pPane->GetParentTabbedPane(); pParentTab != nullptr && ::IsWindow(pParentTab->m_hWnd)) {
				pParentTab->GetWindowRect(&rcPane);
			}
			else {
				pPane->GetWindowRect(&rcPane);
			}

			if (rcPane.Width() > 0 && rcPane.Height() > 0) {
				pPS->rc = rcPane;
			}
		}
	}
}

void CMainFrame::UpdateIconsForDPI() {
	constexpr auto iHeightTBBase { 23 };  //Base toolbar height at 96 DPI, in px.
	constexpr auto iHeightImgBase { 16 }; //Base image height for toolbar and menus.
	const auto flDPIScale = ut::GetDPIScaleForHWND(m_hWnd);
	const auto iHeightTBCurr = std::lround(iHeightTBBase * flDPIScale);
	const auto iHeightImg = std::lround(iHeightImgBase * flDPIScale);

	CMFCToolBar::m_bDontScaleImages = TRUE;
	const auto pImgTB = CMFCToolBar::GetImages();
	pImgTB->Clear();
	pImgTB->SetImageSize({ iHeightImg, iHeightImg });
	CMFCToolBar::SetSizes({ iHeightTBCurr, iHeightTBCurr }, { iHeightImg, iHeightImg });
	pImgTB->SmoothResize(1.0); //Reset m_sizeImageDest back to 1:1 with m_sizeImage.

	auto& sett = theApp.GetAppSettings();
	sett.RecreateCMDIcons(iHeightImg, iHeightImg);

	const auto iBtnCount = m_wndToolBar.GetCount();
	for (int i = 0; i < iBtnCount; ++i) {
		UINT uID { };
		UINT uStyle { };
		int iImg { };
		m_wndToolBar.GetButtonInfo(i, uID, uStyle, iImg);
		if (uID != 0) {
			if (const auto pData = sett.GetIconDataForCmd(uID); pData != nullptr) {
				pImgTB->AddIcon(pData->hIcon, TRUE);
			}
		}
	}

	const auto hBMPFileOpen = sett.GetIconDataForCmd(IDM_FILE_OPENFILE)->hBmp;
	const auto hBMPDevice = sett.GetIconDataForCmd(IDM_FILE_OPENDEVICE)->hBmp;
	const auto hBMPProcess = sett.GetIconDataForCmd(IDM_FILE_OPENPROCESS)->hBmp;

	if (const auto pMenu = GetMenu(); pMenu != nullptr) {
		const auto pFileMenu = pMenu->GetSubMenu(0); //"File" sub-menu.
		MENUITEMINFOW mii { .cbSize { sizeof(MENUITEMINFOW) }, .fMask { MIIM_BITMAP } };

		if (pFileMenu != nullptr) {
			struct MenuPosIcon { UINT uPos; HBITMAP hBmp; };
			const MenuPosIcon arrFileItems[] { { 0, sett.GetIconDataForCmd(IDM_FILE_NEWFILE)->hBmp },
				{ 1, hBMPFileOpen }, { 2, hBMPDevice }, { 3, hBMPProcess }
			};
			for (const auto& item : arrFileItems) {
				mii.hbmpItem = item.hBmp;
				pFileMenu->SetMenuItemInfoW(item.uPos, &mii, TRUE);
			}

			if (!sett.IsRFLInitialized()) {
				if (const auto pRFLSubMenu = pFileMenu->GetSubMenu(4); pRFLSubMenu != nullptr) {
					sett.RFLInitialize(pRFLSubMenu->m_hMenu, IDM_FILE_RFL00, hBMPFileOpen, hBMPDevice, hBMPProcess);
				}
			}
			else {
				sett.RFLUpdateMenuIcons(hBMPFileOpen, hBMPDevice, hBMPProcess);
			}
		}

		constexpr UINT arrCmdIDs[] { IDM_FILE_SAVE, IDM_TOOLS_SETTINGS, IDM_EDIT_COPYHEX, IDM_EDIT_PASTEHEX, IDM_FIND_SEARCH };
		for (const auto uCmdID : arrCmdIDs) {
			if (const auto pData = sett.GetIconDataForCmd(uCmdID); pData != nullptr) {
				mii.hbmpItem = pData->hBmp;
				pMenu->SetMenuItemInfoW(uCmdID, &mii, FALSE);
			}
		}
	}

	m_wndToolBar.AdjustSizeImmediate();
	::DrawMenuBar(m_hWnd);
}

auto CMainFrame::MDIClientProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR /*uID*/, DWORD_PTR dwData)->LRESULT {
	const auto pMainFrame = reinterpret_cast<CMainFrame*>(dwData);
	if (pMainFrame->GetChildFramesCount() != 0) {
		return DefSubclassProc(hWnd, uMsg, wParam, lParam);
	}

	switch (uMsg) {
	case WM_PAINT:
	{
		CPaintDC dc(FromHandle(hWnd));
		CRect rcText;
		::GetClientRect(hWnd, rcText);
		CRect rcShadow { rcText };
		rcShadow.OffsetRect(2, -2);
		CMemDC dcMem(dc, rcText);
		auto pDC = &dcMem.GetDC();

		pDC->FillSolidRect(rcText, RGB(200, 200, 200)); //Bk color.
		pDC->SelectObject(m_fontMDIClient);
		pDC->SetBkMode(TRANSPARENT);
		pDC->SetTextColor(RGB(220, 220, 220)); //Shadow color.
		pDC->DrawTextW(ut::GetAppName().data(), static_cast<int>(ut::GetAppName().size()), rcShadow, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
		pDC->SetTextColor(RGB(203, 203, 203)); //Text color.
		pDC->DrawTextW(ut::GetAppName().data(), static_cast<int>(ut::GetAppName().size()), rcText, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
	}
	break;
	case WM_SIZE:
		MDIClientSize(hWnd, wParam, lParam);
		break;
	case WM_LBUTTONDBLCLK:
		theApp.OnFileOpenFile();
		break;
	default:
		break;
	}

	return DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

void CMainFrame::MDIClientSize(HWND hWnd, WPARAM /*wParam*/, LPARAM lParam) {
	const auto iTargetWidth = static_cast<int>(LOWORD(lParam)) - 150;
	if (iTargetWidth <= 0) {
		m_fontMDIClient.DeleteObject();
		return;
	}

	const HDC hDC = ::GetDC(hWnd);
	if (hDC == nullptr) {
		return;
	}

	constexpr int iRefHeight = -100; //Large reference height for accurate sub-pixel ratio.
	LOGFONTW lf { .lfHeight = iRefHeight, .lfPitchAndFamily = FIXED_PITCH, .lfFaceName = L"Consolas" };
	CFont fontRef;
	fontRef.CreateFontIndirectW(&lf);
	const auto hOldFont = ::SelectObject(hDC, fontRef.GetSafeHandle());
	SIZE sizeRef { };
	const auto wsvAppName = ut::GetAppName();
	::GetTextExtentPoint32W(hDC, wsvAppName.data(), static_cast<int>(wsvAppName.size()), &sizeRef);
	::SelectObject(hDC, hOldFont);
	::ReleaseDC(hWnd, hDC);

	if (sizeRef.cx > 0) {
		lf.lfHeight = -std::lround((static_cast<double>(iTargetWidth) / sizeRef.cx) * -iRefHeight);
		m_fontMDIClient.DeleteObject();
		m_fontMDIClient.CreateFontIndirectW(&lf);
	}

	::RedrawWindow(hWnd, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
}