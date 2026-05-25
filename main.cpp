#define _CRT_SECURE_NO_WARNINGS
// Smart Traffic Violation Management System - Reference Style Win32 UI
// Visual Studio x64 | Oracle ODBC DSN: TrafficDB_DSN | User: TRAFFIC_DB

#include <windows.h>
#include <commctrl.h>
#include <sqlext.h>
#include <string>
#include <vector>
#include <sstream>
#include <ctime>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <cstring>

#pragma comment(lib,"comctl32.lib")
#pragma comment(lib,"odbc32.lib")
#pragma comment(lib,"user32.lib")
#pragma comment(lib,"gdi32.lib")

using namespace std;

// ================= IDs =================
#define ID_LOGIN_USER 1001
#define ID_LOGIN_PASS 1002
#define ID_LOGIN_BTN  1003
#define ID_SIDEBAR_BASE 2000
#define ID_RECORD_ID   2999
#define ID_INPUT_BASE  3000
#define ID_BTN_SAVE    4001
#define ID_BTN_VIEW    4002
#define ID_BTN_DELETE  4003
#define ID_BTN_CLEAR   4004
#define ID_BTN_UPDATE  4005
#define ID_BTN_SEARCH  4006
#define ID_GRID        6000
#define ID_QUICK_BASE  7000
#define ID_SEARCH_BOX  7100
#define ID_REPORT_TYPE     8001
#define ID_REPORT_FROM     8002
#define ID_REPORT_TO       8003
#define ID_REPORT_GENERATE 8004
#define ID_REPORT_EXPORT   8005
#define ID_REPORT_CHART    8006

// ================= Database =================
const char* DSN_NAME = "TrafficDB_DSN";
const char* DB_USER  = "TRAFFIC_DB";
const char* DB_PASS_PLACEHOLDER = "YOUR_PASSWORD_HERE";

// ================= Globals =================
HINSTANCE gInst;
HWND gMain = NULL, gGrid = NULL, gTitle = NULL, gContent = NULL, gLogin = NULL;
HFONT fTitle, fHeader, fNormal, fSmall, fBigNumber;
SQLHENV hEnv = NULL;
SQLHDBC hDbc = NULL;
string gPassword = DB_PASS_PLACEHOLDER;
int gModule = 0;
vector<HWND> gDynamicControls;

struct ReportItem { string name; int count; COLORREF color; };
vector<ReportItem> gReportData;
int gReportTotal = 0;
string gReportTitle = "Violation Report Summary";
string gReportTotalText = "Total Violations: ";
HWND gReportChart = NULL;

COLORREF C_DARK      = RGB(12, 28, 48);
COLORREF C_DARK2     = RGB(7, 18, 32);
COLORREF C_BG        = RGB(246, 248, 252);
COLORREF C_WHITE     = RGB(255, 255, 255);
COLORREF C_BORDER    = RGB(224, 229, 237);
COLORREF C_BLUE      = RGB(20, 105, 215);
COLORREF C_GREEN     = RGB(30, 165, 85);
COLORREF C_ORANGE    = RGB(247, 126, 25);
COLORREF C_PURPLE    = RGB(142, 74, 196);
COLORREF C_RED       = RGB(226, 65, 55);
COLORREF C_TEAL      = RGB(0, 151, 154);
COLORREF C_TEXT      = RGB(25, 35, 48);

// ================= Utility =================
string esc(string s) {
    size_t p = 0;
    while ((p = s.find("'", p)) != string::npos) { s.insert(p, "'"); p += 2; }
    return s;
}

void Msg(HWND h, const string& m, const char* t = "Info", UINT icon = MB_ICONINFORMATION) {
    MessageBox(h, m.c_str(), t, MB_OK | icon);
}

string OdbcError(SQLSMALLINT type, SQLHANDLE h) {
    SQLCHAR state[8] = {0}, msg[1024] = {0};
    SQLINTEGER native = 0;
    SQLSMALLINT len = 0;
    if (SQL_SUCCEEDED(SQLGetDiagRec(type, h, 1, state, &native, msg, sizeof(msg), &len))) {
        return "SQL State: " + string((char*)state) + "\nError: " + string((char*)msg);
    }
    return "Unknown database error. Check table/column names or connection.";
}

bool ConnectDB(const string& pass) {
    if (hDbc) return true;
    if (SQLAllocHandle(SQL_HANDLE_ENV, SQL_NULL_HANDLE, &hEnv) != SQL_SUCCESS) return false;
    SQLSetEnvAttr(hEnv, SQL_ATTR_ODBC_VERSION, (void*)SQL_OV_ODBC3, 0);
    if (SQLAllocHandle(SQL_HANDLE_DBC, hEnv, &hDbc) != SQL_SUCCESS) return false;

    string cs = "DSN=" + string(DSN_NAME) + ";UID=" + DB_USER + ";PWD=" + pass + ";";
    SQLCHAR out[1024]; SQLSMALLINT outlen = 0;
    SQLRETURN r = SQLDriverConnect(hDbc, NULL, (SQLCHAR*)cs.c_str(), SQL_NTS, out, sizeof(out), &outlen, SQL_DRIVER_NOPROMPT);
    if (!SQL_SUCCEEDED(r)) {
        string e = OdbcError(SQL_HANDLE_DBC, hDbc);
        SQLFreeHandle(SQL_HANDLE_DBC, hDbc); hDbc = NULL;
        SQLFreeHandle(SQL_HANDLE_ENV, hEnv); hEnv = NULL;
        return false;
    }
    return true;
}

bool Exec(const string& q, HWND h, const char* ok) {
    SQLHSTMT st;
    SQLAllocHandle(SQL_HANDLE_STMT, hDbc, &st);
    SQLRETURN r = SQLExecDirect(st, (SQLCHAR*)q.c_str(), SQL_NTS);
    if (!SQL_SUCCEEDED(r)) {
        string e = OdbcError(SQL_HANDLE_STMT, st);
        SQLFreeHandle(SQL_HANDLE_STMT, st);
        Msg(h, e, "SQL Error", MB_ICONERROR);
        return false;
    }
    SQLFreeHandle(SQL_HANDLE_STMT, st);
    if (ok) Msg(h, ok);
    return true;
}

string Scalar(const string& q) {
    SQLHSTMT st;
    SQLAllocHandle(SQL_HANDLE_STMT, hDbc, &st);
    SQLCHAR b[256] = "0";
    if (SQL_SUCCEEDED(SQLExecDirect(st, (SQLCHAR*)q.c_str(), SQL_NTS)) && SQLFetch(st) == SQL_SUCCESS) {
        SQLGetData(st, 1, SQL_C_CHAR, b, 255, NULL);
    }
    SQLFreeHandle(SQL_HANDLE_STMT, st);
    return (char*)b;
}

// ================= UI Helpers =================
// ================= UI Helpers =================
HBRUSH Brush(COLORREF c) {
    return CreateSolidBrush(c);
}

HWND C(const char* cls, const char* txt, DWORD style, int x, int y, int w, int h, HWND parent, int id = 0) {
    HWND ctrl = CreateWindow(
        cls,
        txt,
        WS_CHILD | WS_VISIBLE | style,
        x,
        y,
        w,
        h,
        parent,
        (HMENU)(INT_PTR)id,
        gInst,
        NULL
    );

    if (gContent != NULL && parent == gContent) {
        gDynamicControls.push_back(ctrl);
    }

    return ctrl;
}

void Font(HWND h, HFONT f) {
    if (h) {
        SendMessage(h, WM_SETFONT, (WPARAM)f, TRUE);
    }
}

HWND Label(const char* t, int x, int y, int w, int h, HWND p, HFONT f = NULL, DWORD style = 0, int id = 0) {
    HWND a = C("STATIC", t, style, x, y, w, h, p, id);
    Font(a, f ? f : fNormal);
    return a;
}

HWND Input(int x, int y, int w, HWND p, int id, const char* text = "") {
    HWND e = C(
        "EDIT",
        text,
        WS_BORDER | ES_AUTOHSCROLL,
        x,
        y,
        w,
        28,
        p,
        id
    );

    Font(e, fNormal);
    return e;
}

// Date picker control for report dates
HWND DatePicker(int x, int y, int w, HWND p, int id) {
    HWND d = CreateWindowEx(
        0,
        DATETIMEPICK_CLASS,
        "",
        WS_CHILD | WS_VISIBLE | WS_BORDER | DTS_SHORTDATEFORMAT,
        x,
        y,
        w,
        28,
        p,
        (HMENU)(INT_PTR)id,
        gInst,
        NULL
    );

    Font(d, fNormal);

    if (gContent != NULL && p == gContent) {
        gDynamicControls.push_back(d);
    }

    return d;
}



// Get date from DatePicker in DD/MM/YYYY format for Oracle TO_DATE
string GetDatePickerValue(int id) {
    HWND hDate = GetDlgItem(gContent, id);

    SYSTEMTIME st;
    DateTime_GetSystemtime(hDate, &st);

    char dateText[20];

    sprintf(
        dateText,
        "%02d/%02d/%04d",
        st.wDay,
        st.wMonth,
        st.wYear
    );

    return string(dateText);
}

void SetDatePickerValue(int id, int day, int month, int year) {
    HWND hDate = GetDlgItem(gContent, id);

    SYSTEMTIME st = { 0 };
    st.wDay = day;
    st.wMonth = month;
    st.wYear = year;

    DateTime_SetSystemtime(hDate, GDT_VALID, &st);
}

void SetDatePickerFromString(int id, string dateText) {
    int day = 1, month = 1, year = 2025;

    sscanf(dateText.c_str(), "%d/%d/%d", &day, &month, &year);

    SYSTEMTIME st = { 0 };
    st.wDay = day;
    st.wMonth = month;
    st.wYear = year;

    HWND hDate = GetDlgItem(gContent, id);
    DateTime_SetSystemtime(hDate, GDT_VALID, &st);
}

HWND Btn(const char* t, int x, int y, int w, int h, HWND p, int id) {
    HWND b = C(
        "BUTTON",
        t,
        BS_OWNERDRAW,
        x,
        y,
        w,
        h,
        p,
        id
    );

    Font(b, fNormal);
    return b;
}

string Get(int id) {
    char b[512];
    GetDlgItemText(gContent, id, b, 512);
    return b;
}

bool IsNumber(const string& s) {
    if (s.empty()) return false;

    for (char c : s) {
        if (!isdigit((unsigned char)c)) {
            return false;
        }
    }

    return true;
}

bool ValidateInputs(const vector<string>& fields, const vector<string>& labels, const vector<string>& numericFields) {
    for (size_t i = 0; i < fields.size(); ++i) {
        if (fields[i].empty()) {
            Msg(gMain, labels[i] + " cannot be empty.", "Validation Error", MB_ICONWARNING);
            return false;
        }
    }

    for (size_t i = 0; i < numericFields.size(); ++i) {
        if (!IsNumber(numericFields[i])) {
            Msg(gMain, "Numeric fields must contain digits only.", "Validation Error", MB_ICONWARNING);
            return false;
        }
    }

    return true;
}




void ClearContent() {
    for (HWND ctrl : gDynamicControls) {
        if (ctrl && IsWindow(ctrl)) DestroyWindow(ctrl);
    }

    gDynamicControls.clear();
    gGrid = NULL;
    gReportChart = NULL;
}

void SetPageTitle(const char* title) {
    SetWindowText(gTitle, title);

    RECT topArea = { 220, 0, 1260, 65 };
    InvalidateRect(gMain, &topArea, TRUE);
    InvalidateRect(gTitle, NULL, TRUE);
    UpdateWindow(gTitle);
}

// ================= Custom Card Control =================
struct CardInfo {
    string title, value, sub;
    COLORREF color;
};

LRESULT CALLBACK CardProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: return 0;
    case WM_NCDESTROY: {
        CardInfo* info = (CardInfo*)GetWindowLongPtr(h, GWLP_USERDATA);
        delete info;
        break;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        RECT r; GetClientRect(h, &r);
        CardInfo* info = (CardInfo*)GetWindowLongPtr(h, GWLP_USERDATA);
        COLORREF color = info ? info->color : C_BLUE;

        HBRUSH bg = CreateSolidBrush(color);
        HPEN pen = CreatePen(PS_SOLID, 1, color);
        HGDIOBJ oldPen = SelectObject(dc, pen);
        HGDIOBJ oldBrush = SelectObject(dc, bg);
        RoundRect(dc, r.left, r.top, r.right, r.bottom, 14, 14);
        SelectObject(dc, oldBrush); SelectObject(dc, oldPen);
        DeleteObject(bg); DeleteObject(pen);

        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(255,255,255));
        SelectObject(dc, fSmall);
        RECT rt = {14, 12, r.right - 12, 34};
        DrawText(dc, info ? info->title.c_str() : "Card", -1, &rt, DT_LEFT | DT_SINGLELINE);

        SelectObject(dc, fBigNumber);
        RECT rv = {14, 35, r.right - 14, 72};
        DrawText(dc, info ? info->value.c_str() : "0", -1, &rv, DT_LEFT | DT_SINGLELINE);

        SelectObject(dc, fSmall);
        RECT rs = {14, 75, r.right - 14, 98};
        DrawText(dc, info ? info->sub.c_str() : "View Details", -1, &rs, DT_LEFT | DT_SINGLELINE);

        EndPaint(h, &ps);
        return 0;
    }
    }
    return DefWindowProc(h, msg, wp, lp);
}

HWND AddCard(const char* title, const string& value, const char* sub, int x, int y, COLORREF color) {
    HWND h = C("SmartCard", "", 0, x, y, 140, 110, gContent, 0);
    CardInfo* info = new CardInfo{title, value, sub, color};
    SetWindowLongPtr(h, GWLP_USERDATA, (LONG_PTR)info);
    InvalidateRect(h, NULL, TRUE);
    return h;
}

// ================= Grid =================
void MakeGrid(vector<string> cols, vector<int> widths, int x, int y, int w, int h) {
    gGrid = C(WC_LISTVIEW, "", WS_BORDER | LVS_REPORT | LVS_SINGLESEL, x, y, w, h, gContent, ID_GRID);
    ListView_SetExtendedListViewStyle(gGrid, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);
    for (size_t i = 0; i < cols.size(); ++i) {
        LVCOLUMN c = {0};
        c.mask = LVCF_TEXT | LVCF_WIDTH;
        c.pszText = (LPSTR)cols[i].c_str();
        c.cx = widths[i];
        ListView_InsertColumn(gGrid, (int)i, &c);
    }
}

void Row(int r, vector<string> cells) {
    for (size_t c = 0; c < cells.size(); ++c) {
        LVITEM it = {0};
        it.mask = LVIF_TEXT;
        it.iItem = r;
        it.iSubItem = (int)c;
        it.pszText = (LPSTR)cells[c].c_str();
        if (c == 0) ListView_InsertItem(gGrid, &it);
        else ListView_SetItemText(gGrid, r, (int)c, (LPSTR)cells[c].c_str());
    }
}

void FillGrid(const string& q, int cols) {
    if (!gGrid || !hDbc) return;
    SQLHSTMT st;
    SQLAllocHandle(SQL_HANDLE_STMT, hDbc, &st);
    if (!SQL_SUCCEEDED(SQLExecDirect(st, (SQLCHAR*)q.c_str(), SQL_NTS))) {
        Msg(gMain, OdbcError(SQL_HANDLE_STMT, st), "SQL Error", MB_ICONERROR);
        SQLFreeHandle(SQL_HANDLE_STMT, st);
        return;
    }
    SQLCHAR b[12][512];
    int r = 0;
    while (SQLFetch(st) == SQL_SUCCESS) {
        vector<string> v;
        for (int i = 0; i < cols; i++) {
            b[i][0] = 0;
            SQLGetData(st, i + 1, SQL_C_CHAR, b[i], 511, NULL);
            v.push_back((char*)b[i]);
        }
        Row(r++, v);
    }
    SQLFreeHandle(SQL_HANDLE_STMT, st);
}

// ================= Dashboard =================
void Dashboard() {
    gModule = 0;
    ClearContent();
    SetPageTitle("Dashboard");

    AddCard("Drivers", Scalar("SELECT TO_CHAR(COUNT(*)) FROM DRIVER"), "Total Drivers", 250, 75, C_BLUE);
    AddCard("Vehicles", Scalar("SELECT TO_CHAR(COUNT(*)) FROM VEHICLE"), "Total Vehicles", 405, 75, C_GREEN);
    AddCard("Violations", Scalar("SELECT TO_CHAR(COUNT(*)) FROM VIOLATION"), "Total Violations", 560, 75, C_ORANGE);
    AddCard("Fines", Scalar("SELECT NVL(TO_CHAR(SUM(AMOUNT)),'0') FROM FINE"), "Total Fine Amount", 715, 75, C_PURPLE);
    AddCard("Payments", Scalar("SELECT NVL(TO_CHAR(COUNT(*)),'0') FROM PAYMENT"), "Total Payments", 870, 75, C_RED);
    AddCard("Pending", Scalar("SELECT NVL(TO_CHAR(SUM(AMOUNT)),'0') FROM FINE WHERE UPPER(STATUS) LIKE '%PENDING%'"), "Pending Fines", 1025, 75, C_TEAL);

    Label("Recent Violations", 250, 215, 250, 28, gContent, fHeader);
    MakeGrid(
        { "ID", "Date", "Vehicle No", "Driver", "Violation Type", "Location", "Fine", "Status" },
        { 45, 100, 100, 125, 140, 160, 65, 75 },
        250,
        250,
        850,
        330
    );

    FillGrid(
        "SELECT TO_CHAR(v.VIOLATION_ID), TO_CHAR(v.VIOLATION_DATE,'DD-MON-YYYY'), veh.PLATE_NUMBER, "
        "NVL(d.NAME,'N/A'), NVL(vt.VIOLATION_NAME,'N/A'), NVL(c.LOCATION,'N/A'), "
        "NVL(TO_CHAR(f.AMOUNT),'0'), NVL(f.STATUS,'N/A') "
        "FROM VIOLATION v "
        "LEFT JOIN VEHICLE veh ON veh.VEHICLE_ID=v.VEHICLE_ID "
        "LEFT JOIN DRIVER d ON d.DRIVER_ID=v.DRIVER_ID "
        "LEFT JOIN VIOLATION_TYPE vt ON vt.VIOLATION_TYPE_ID=v.VIOLATION_TYPE_ID "
        "LEFT JOIN CAMERA c ON c.CAMERA_ID=v.CAMERA_ID "
        "LEFT JOIN FINE f ON f.VIOLATION_ID=v.VIOLATION_ID "
        "WHERE ROWNUM<=20 ORDER BY v.VIOLATION_ID DESC", 8);

    Label("Quick Actions", 1130, 215, 180, 28, gContent, fHeader);
    Btn("Add Driver", 1130, 255, 160, 34, gContent, ID_QUICK_BASE + 1);
    Btn("Add Vehicle", 1130, 300, 160, 34, gContent, ID_QUICK_BASE + 2);
    Btn("Add Violation", 1130, 345, 160, 34, gContent, ID_QUICK_BASE + 5);
    Btn("Collect Payment", 1130, 390, 160, 34, gContent, ID_QUICK_BASE + 7);
    Btn("View Reports", 1130, 435, 160, 34, gContent, ID_QUICK_BASE + 8);
}

// ================= Module Config =================
struct Module {
    string title, table, idcol;
    vector<string> labels, cols, selectCols, insertCols;
    vector<int> widths;
};

Module M() {
    switch (gModule) {
    case 1: return {"Driver Management", "DRIVER", "DRIVER_ID",
        {"Name", "CNIC", "License No", "Phone"},
        {"Driver ID", "Name", "CNIC", "License No", "Phone"},
        {"TO_CHAR(DRIVER_ID)", "NAME", "CNIC", "LICENSE_NO", "PHONE"},
        {"NAME", "CNIC", "LICENSE_NO", "PHONE"}, {80, 190, 160, 150, 140}};
    case 2: return {"Vehicle Management", "VEHICLE", "VEHICLE_ID",
        {"Plate Number", "Vehicle Type", "Owner Name", "Owner CNIC"},
        {"Vehicle ID", "Plate No", "Type", "Owner", "CNIC"},
        {"TO_CHAR(VEHICLE_ID)", "PLATE_NUMBER", "VEHICLE_TYPE", "OWNER_NAME", "OWNER_CNIC"},
        {"PLATE_NUMBER", "VEHICLE_TYPE", "OWNER_NAME", "OWNER_CNIC"}, {90, 140, 140, 190, 170}};
    case 3: return {"Camera Management", "CAMERA", "CAMERA_ID",
        {"Location", "Camera Type", "Status"},
        {"Camera ID", "Location", "Type", "Status"},
        {"TO_CHAR(CAMERA_ID)", "LOCATION", "CAMERA_TYPE", "CAMERA_STATUS"},
        {"LOCATION", "CAMERA_TYPE", "CAMERA_STATUS"}, {90, 360, 170, 140}};
    case 4: return {"Violation Type", "VIOLATION_TYPE", "VIOLATION_TYPE_ID",
        {"Violation Name", "Fine Amount"},
        {"Type ID", "Violation Name", "Fine Amount"},
        {"TO_CHAR(VIOLATION_TYPE_ID)", "VIOLATION_NAME", "TO_CHAR(FINE_AMOUNT)"},
        {"VIOLATION_NAME", "FINE_AMOUNT"}, {90, 350, 160}};
    case 5: return {"Violation Management", "VIOLATION", "VIOLATION_ID",
        {"Vehicle ID", "Driver ID", "Camera ID", "Violation Type ID", "Speed"},
        {"Violation ID", "Vehicle", "Driver", "Camera", "Type", "Speed", "Date"},
        {"TO_CHAR(VIOLATION_ID)", "TO_CHAR(VEHICLE_ID)", "TO_CHAR(DRIVER_ID)", "TO_CHAR(CAMERA_ID)", "TO_CHAR(VIOLATION_TYPE_ID)", "TO_CHAR(SPEED_RECORDED)", "TO_CHAR(VIOLATION_DATE,'YYYY-MM-DD')"},
        {"VEHICLE_ID", "DRIVER_ID", "CAMERA_ID", "VIOLATION_TYPE_ID", "SPEED_RECORDED"}, {85, 80, 80, 80, 80, 80, 120}};
    case 6: return {"Fine Management", "FINE", "FINE_ID",
        {"Violation ID", "Amount", "Status"},
        {"Fine ID", "Violation ID", "Amount", "Due Date", "Status"},
        {"TO_CHAR(FINE_ID)", "TO_CHAR(VIOLATION_ID)", "TO_CHAR(AMOUNT)", "TO_CHAR(DUE_DATE,'YYYY-MM-DD')", "STATUS"},
        {"VIOLATION_ID", "AMOUNT", "STATUS"}, {80, 110, 120, 140, 140}};
    default: return {"Payment Management", "PAYMENT", "PAYMENT_ID",
        {"Fine ID", "Payment Method", "Payment Status"},
        {"Payment ID", "Fine ID", "Payment Date", "Method", "Status"},
        {"TO_CHAR(PAYMENT_ID)", "TO_CHAR(FINE_ID)", "TO_CHAR(PAYMENT_DATE,'YYYY-MM-DD')", "PAYMENT_METHOD", "PAYMENT_STATUS"},
        {"FINE_ID", "PAYMENT_METHOD", "PAYMENT_STATUS"}, {95, 100, 150, 160, 140}};
    }
}

void ViewModule() {
    Module m = M();
    if (!gGrid) return;
    ListView_DeleteAllItems(gGrid);
    string q = "SELECT ";
    for (size_t i = 0; i < m.selectCols.size(); ++i) { if (i) q += ","; q += m.selectCols[i]; }
    q += " FROM " + m.table + " ORDER BY " + m.idcol;
    FillGrid(q, (int)m.selectCols.size());
}

string BuildInsertQuery(Module m) {
    string q;

    if (m.table == "VIOLATION") {
        q = "INSERT INTO VIOLATION (VIOLATION_ID,VEHICLE_ID,DRIVER_ID,CAMERA_ID,VIOLATION_TYPE_ID,SPEED_RECORDED,VIOLATION_DATE) VALUES ((SELECT NVL(MAX(VIOLATION_ID),0)+1 FROM VIOLATION)," +
            Get(3000) + "," + Get(3001) + "," + Get(3002) + "," + Get(3003) + "," + Get(3004) + ",SYSDATE)";
    }
    else if (m.table == "FINE") {
        q = "INSERT INTO FINE (FINE_ID,VIOLATION_ID,AMOUNT,STATUS,DUE_DATE) VALUES ((SELECT NVL(MAX(FINE_ID),0)+1 FROM FINE)," + Get(3000) + "," + Get(3001) + ",'" + esc(Get(3002)) + "',SYSDATE+14)";
    }
    else if (m.table == "PAYMENT") {
        q = "INSERT INTO PAYMENT (PAYMENT_ID,FINE_ID,PAYMENT_METHOD,PAYMENT_STATUS,PAYMENT_DATE) VALUES ((SELECT NVL(MAX(PAYMENT_ID),0)+1 FROM PAYMENT)," + Get(3000) + ",'" + esc(Get(3001)) + "','" + esc(Get(3002)) + "',SYSDATE)";
    }
    else {
        q = "INSERT INTO " + m.table + " (" + m.idcol;
        for (auto& c : m.insertCols) q += "," + c;
        q += ") VALUES ((SELECT NVL(MAX(" + m.idcol + "),0)+1 FROM " + m.table + ")";
        for (size_t i = 0; i < m.insertCols.size(); ++i) {
            string v = Get(ID_INPUT_BASE + (int)i);
            bool num = (m.insertCols[i].find("ID") != string::npos || m.insertCols[i].find("AMOUNT") != string::npos || m.insertCols[i].find("SPEED") != string::npos || m.insertCols[i].find("FINE_AMOUNT") != string::npos);
            if (num) q += "," + (v.empty() ? "0" : v);
            else q += ",'" + esc(v) + "'";
        }
        q += ")";
    }

    return q;
}

bool ValidateModuleInputs(Module m) {
    vector<string> fields;
    vector<string> numeric;

    for (size_t i = 0; i < m.insertCols.size(); ++i) {
        string v = Get(ID_INPUT_BASE + (int)i);
        fields.push_back(v);

        bool isNumeric = (m.insertCols[i].find("ID") != string::npos ||
                          m.insertCols[i].find("AMOUNT") != string::npos ||
                          m.insertCols[i].find("SPEED") != string::npos ||
                          m.insertCols[i].find("FINE_AMOUNT") != string::npos);
        if (isNumeric) numeric.push_back(v);
    }

    return ValidateInputs(fields, m.labels, numeric);
}

void SaveModule() {
    Module m = M();
    if (!ValidateModuleInputs(m)) return;

    string q = BuildInsertQuery(m);
    if (Exec(q, gMain, "Record saved successfully.")) ViewModule();
}

void DeleteModule() {
    Module m = M();
    string id = Get(ID_RECORD_ID);
    if (id.empty()) {
        Msg(gMain, "Enter Record ID to delete.", "Warning", MB_ICONWARNING);
        return;
    }
    if (!IsNumber(id)) {
        Msg(gMain, "ID must be numeric.", "Validation Error", MB_ICONWARNING);
        return;
    }
    if (MessageBox(gMain, "Are you sure you want to delete this record?", "Confirm Delete", MB_YESNO | MB_ICONQUESTION) != IDYES) return;
    if (Exec("DELETE FROM " + m.table + " WHERE " + m.idcol + "=" + id, gMain, "Record deleted.")) ViewModule();
}

void UpdateModule() {
    Module m = M();
    string id = Get(ID_RECORD_ID);

    if (id.empty() || !IsNumber(id)) {
        Msg(gMain, "Enter numeric Record ID before update.", "Validation Error", MB_ICONWARNING);
        return;
    }

    string q;

    if (m.table == "VIOLATION") {
        if (!ValidateModuleInputs(m)) return;
        q = "UPDATE VIOLATION SET VEHICLE_ID=" + Get(3000) +
            ", DRIVER_ID=" + Get(3001) +
            ", CAMERA_ID=" + Get(3002) +
            ", VIOLATION_TYPE_ID=" + Get(3003) +
            ", SPEED_RECORDED=" + Get(3004) +
            " WHERE VIOLATION_ID=" + id;
    }
    else if (m.table == "FINE") {
        if (!ValidateModuleInputs(m)) return;
        q = "UPDATE FINE SET VIOLATION_ID=" + Get(3000) +
            ", AMOUNT=" + Get(3001) +
            ", STATUS='" + esc(Get(3002)) + "' WHERE FINE_ID=" + id;
    }
    else if (m.table == "PAYMENT") {
        if (!ValidateModuleInputs(m)) return;
        q = "UPDATE PAYMENT SET FINE_ID=" + Get(3000) +
            ", PAYMENT_METHOD='" + esc(Get(3001)) +
            "', PAYMENT_STATUS='" + esc(Get(3002)) + "' WHERE PAYMENT_ID=" + id;
    }
    else {
        if (!ValidateModuleInputs(m)) return;
        q = "UPDATE " + m.table + " SET ";
        for (size_t i = 0; i < m.insertCols.size(); ++i) {
            string v = Get(ID_INPUT_BASE + (int)i);
            bool num = (m.insertCols[i].find("ID") != string::npos || m.insertCols[i].find("AMOUNT") != string::npos || m.insertCols[i].find("SPEED") != string::npos || m.insertCols[i].find("FINE_AMOUNT") != string::npos);
            if (i) q += ", ";
            q += m.insertCols[i] + "=";
            q += num ? v : ("'" + esc(v) + "'");
        }
        q += " WHERE " + m.idcol + "=" + id;
    }

    if (Exec(q, gMain, "Record updated successfully.")) ViewModule();
}

void SearchModule() {
    Module m = M();
    if (!gGrid) return;

    char buff[512];
    GetDlgItemText(gContent, ID_SEARCH_BOX, buff, 512);
    string term = esc(buff);

    if (term.empty()) {
        ViewModule();
        return;
    }

    ListView_DeleteAllItems(gGrid);

    string q = "SELECT ";
    for (size_t i = 0; i < m.selectCols.size(); ++i) {
        if (i) q += ",";
        q += m.selectCols[i];
    }

    q += " FROM " + m.table + " WHERE ";

    for (size_t i = 0; i < m.selectCols.size(); ++i) {
        if (i) q += " OR ";
        q += "UPPER(" + m.selectCols[i] + ") LIKE UPPER('%" + term + "%')";
    }

    q += " ORDER BY " + m.idcol;
    FillGrid(q, (int)m.selectCols.size());
}

void ClearInputs() {
    SetDlgItemText(gContent, ID_RECORD_ID, "");
    for (int i = 0; i < 10; i++) SetDlgItemText(gContent, ID_INPUT_BASE + i, "");
    SetDlgItemText(gContent, ID_SEARCH_BOX, "");
}

void ModuleUI(int mod) {
    gModule = mod;
    ClearContent();
    Module m = M();
    SetPageTitle(m.title.c_str());

    // Form card - same layout
    int panelHeight = (m.labels.size() > 4) ? 310 : 265;
    HWND panel = C("STATIC", "", SS_ETCHEDFRAME, 250, 75, 380, panelHeight, gContent, 0);
    Label(m.title.c_str(), 270, 92, 250, 25, gContent, fHeader);

    Label("Record ID", 270, 128, 125, 22, gContent, fNormal);
    Input(405, 126, 190, gContent, ID_RECORD_ID);

    int y = 165;
    for (size_t i = 0; i < m.labels.size(); ++i) {
        Label(m.labels[i].c_str(), 270, y, 125, 22, gContent, fNormal);
        Input(405, y - 2, 190, gContent, ID_INPUT_BASE + (int)i);
        y += 36;
    }

    int btnY = 305;

    if (m.labels.size() > 4) {
        btnY = 345;
    }

    Btn("Save", 270, btnY, 70, 32, gContent, ID_BTN_SAVE);
    Btn("Update", 348, btnY, 78, 32, gContent, ID_BTN_UPDATE);
    Btn("Delete", 434, btnY, 75, 32, gContent, ID_BTN_DELETE);
    Btn("Clear", 517, btnY, 75, 32, gContent, ID_BTN_CLEAR);

    // Search section - same layout
    Label("Search / Records", 660, 92, 180, 25, gContent, fHeader);
    Input(660, 128, 430, gContent, ID_SEARCH_BOX, "");
    Btn("Search", 1100, 128, 80, 28, gContent, ID_BTN_SEARCH);
    Btn("View All", 1188, 128, 80, 28, gContent, ID_BTN_VIEW);

    // Wider table grid to remove horizontal scrollbar
    MakeGrid(m.cols, m.widths, 660, 170, 720, 385);

    ViewModule();
}

// ================= Reports Module =================

void SetDefaultReportDateRange();

string GetReportDateWhere(const string& dateColumn) {
    string fromDate = GetDatePickerValue(ID_REPORT_FROM);
    string toDate = GetDatePickerValue(ID_REPORT_TO);

    return " WHERE TRUNC(" + dateColumn + ") BETWEEN TO_DATE('" + esc(fromDate) + "','DD/MM/YYYY') "
        "AND TO_DATE('" + esc(toDate) + "','DD/MM/YYYY') ";
}

void LoadReportData() {
    gReportData.clear();
    gReportTotal = 0;

    HWND combo = GetDlgItem(gContent, ID_REPORT_TYPE);
    int selected = (int)SendMessage(combo, CB_GETCURSEL, 0, 0);

    string q;

    if (selected == 0) {
        gReportTitle = "Violation Report Summary";
        gReportTotalText = "Total Violations: ";

        string where = GetReportDateWhere("v.VIOLATION_DATE");

        q =
            "SELECT NVL(vt.VIOLATION_NAME,'Unknown'), COUNT(*) "
            "FROM VIOLATION v "
            "LEFT JOIN VIOLATION_TYPE vt ON vt.VIOLATION_TYPE_ID = v.VIOLATION_TYPE_ID "
            + where +
            "GROUP BY vt.VIOLATION_NAME "
            "ORDER BY COUNT(*) DESC";
    }
    else if (selected == 1) {
        gReportTitle = "Fine Report Summary";
        gReportTotalText = "Total Fines: ";

        string where = GetReportDateWhere("f.DUE_DATE");

        q =
            "SELECT NVL(f.STATUS,'Unknown'), COUNT(*) "
            "FROM FINE f "
            + where +
            "GROUP BY f.STATUS "
            "ORDER BY COUNT(*) DESC";
    }
    else {
        gReportTitle = "Payment Report Summary";
        gReportTotalText = "Total Payments: ";

        string where = GetReportDateWhere("p.PAYMENT_DATE");

        q =
            "SELECT NVL(p.PAYMENT_STATUS,'Unknown'), COUNT(*) "
            "FROM PAYMENT p "
            + where +
            "GROUP BY p.PAYMENT_STATUS "
            "ORDER BY COUNT(*) DESC";
    }

    COLORREF colors[] = { C_BLUE, C_ORANGE, C_GREEN, C_RED, C_PURPLE, C_TEAL };

    SQLHSTMT st;
    SQLAllocHandle(SQL_HANDLE_STMT, hDbc, &st);

    if (SQL_SUCCEEDED(SQLExecDirect(st, (SQLCHAR*)q.c_str(), SQL_NTS))) {
        SQLCHAR name[256];
        SQLCHAR countText[64];
        int index = 0;

        while (SQLFetch(st) == SQL_SUCCESS && index < 6) {
            name[0] = 0;
            countText[0] = 0;

            SQLGetData(st, 1, SQL_C_CHAR, name, 255, NULL);
            SQLGetData(st, 2, SQL_C_CHAR, countText, 63, NULL);

            int c = atoi((char*)countText);
            gReportTotal += c;

            gReportData.push_back({
                (char*)name,
                c,
                colors[index % 6]
                });

            index++;
        }
    }
    else {
        Msg(gMain, OdbcError(SQL_HANDLE_STMT, st), "Report SQL Error", MB_ICONERROR);
    }

    SQLFreeHandle(SQL_HANDLE_STMT, st);

    if (gReportData.empty()) {
        gReportData.push_back({ "No Data", 1, RGB(180,180,180) });
        gReportTotal = 1;
    }
}

LRESULT CALLBACK ReportChartProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);

        RECT rc;
        GetClientRect(h, &rc);

        HBRUSH bg = CreateSolidBrush(RGB(255, 255, 255));
        FillRect(dc, &rc, bg);
        DeleteObject(bg);

        HPEN border = CreatePen(PS_SOLID, 1, C_BORDER);
        HBRUSH white = CreateSolidBrush(RGB(255, 255, 255));

        SelectObject(dc, border);
        SelectObject(dc, white);

        RoundRect(dc, 5, 5, rc.right - 5, rc.bottom - 5, 10, 10);

        DeleteObject(border);
        DeleteObject(white);

        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, C_TEXT);

        SelectObject(dc, fHeader);

        RECT title = { 28, 28, rc.right - 25, 55 };
        DrawText(dc, gReportTitle.c_str(), -1, &title, DT_LEFT | DT_SINGLELINE);

        int left = 75;
        int top = 90;
        int size = 190;

        RECT pieRect = { left, top, left + size, top + size };

        if (gReportData.size() == 1) {
            HBRUSH slice = CreateSolidBrush(gReportData[0].color);
            SelectObject(dc, slice);
            Ellipse(dc, pieRect.left, pieRect.top, pieRect.right, pieRect.bottom);
            DeleteObject(slice);
        }
        else {
            double startAngle = 0.0;

            for (size_t i = 0; i < gReportData.size(); i++) {
                double percent = (double)gReportData[i].count / gReportTotal;
                double endAngle = startAngle + percent * 360.0;

                double startRad = startAngle * 3.14159265 / 180.0;
                double endRad = endAngle * 3.14159265 / 180.0;

                int centerX = left + size / 2;
                int centerY = top + size / 2;
                int radius = size / 2;

                int x1 = centerX + (int)(cos(startRad) * radius);
                int y1 = centerY - (int)(sin(startRad) * radius);
                int x2 = centerX + (int)(cos(endRad) * radius);
                int y2 = centerY - (int)(sin(endRad) * radius);

                HBRUSH slice = CreateSolidBrush(gReportData[i].color);
                SelectObject(dc, slice);

                Pie(dc, pieRect.left, pieRect.top, pieRect.right, pieRect.bottom, x1, y1, x2, y2);

                DeleteObject(slice);

                startAngle = endAngle;
            }
        }

        SelectObject(dc, fNormal);

        int legendX = 330;
        int legendY = 100;

        for (size_t i = 0; i < gReportData.size(); i++) {
            HBRUSH lb = CreateSolidBrush(gReportData[i].color);

            RECT colorBox = {
                legendX,
                legendY + (int)i * 32,
                legendX + 16,
                legendY + 16 + (int)i * 32
            };

            FillRect(dc, &colorBox, lb);
            DeleteObject(lb);

            string text;

            if (gReportData[i].name == "No Data") {
                text = "No Data";
            }
            else {
                text = gReportData[i].name + " (" + to_string(gReportData[i].count) + ")";
            }

            TextOut(dc, legendX + 28, legendY + (int)i * 32, text.c_str(), (int)text.length());
        }

        SelectObject(dc, fHeader);

        int displayTotal = gReportData.size() == 1 && gReportData[0].name == "No Data" ? 0 : gReportTotal;

        string total = gReportTotalText + to_string(displayTotal);

        RECT totalRect = { 80, rc.bottom - 70, rc.right - 80, rc.bottom - 35 };
        DrawText(dc, total.c_str(), -1, &totalRect, DT_CENTER | DT_SINGLELINE);

        EndPaint(h, &ps);
        return 0;
    }
    }

    return DefWindowProc(h, msg, wp, lp);
}

void GenerateReport() {
    LoadReportData();

    if (gReportChart && IsWindow(gReportChart)) {
        InvalidateRect(gReportChart, NULL, TRUE);
        UpdateWindow(gReportChart);
    }

    if (gReportData.size() == 1 && gReportData[0].name == "No Data") {
        Msg(gMain, "No report data found for the selected date range.", "No Data", MB_ICONWARNING);
    }
    else {
        Msg(gMain, "Report generated successfully.", "Report");
    }
}

void ExportReport() {
    HWND combo = GetDlgItem(gContent, ID_REPORT_TYPE);
    int selected = (int)SendMessage(combo, CB_GETCURSEL, 0, 0);

    string fileName;

    if (selected == 0)
        fileName = "violation_report.txt";
    else if (selected == 1)
        fileName = "fine_report.txt";
    else
        fileName = "payment_report.txt";

    ofstream file(fileName);

    file << "Smart Traffic Violation Management System\n";
    file << gReportTitle << "\n\n";

    int displayTotal = gReportData.size() == 1 && gReportData[0].name == "No Data" ? 0 : gReportTotal;

    for (auto& item : gReportData) {
        if (item.name != "No Data") {
            file << item.name << ": " << item.count << "\n";
        }
    }

    file << "\n" << gReportTotalText << displayTotal << "\n";

    file.close();

    Msg(
        gMain,
        "Report exported successfully as " + fileName + "\nLocation: project Debug/x64 folder.",
        "Export Complete"
    );
}

void ReportUI() {
    gModule = 8;
    ClearContent();

    SetPageTitle("Reports");

    Label("Report Type", 250, 95, 150, 22, gContent, fHeader);

    HWND combo = C(
        "COMBOBOX",
        "",
        CBS_DROPDOWNLIST | WS_VSCROLL,
        250,
        125,
        180,
        140,
        gContent,
        ID_REPORT_TYPE
    );

    SendMessage(combo, CB_ADDSTRING, 0, (LPARAM)"Violation Report");
    SendMessage(combo, CB_ADDSTRING, 0, (LPARAM)"Fine Report");
    SendMessage(combo, CB_ADDSTRING, 0, (LPARAM)"Payment Report");
    SendMessage(combo, CB_SETCURSEL, 0, 0);

    Font(combo, fNormal);

    Label("From Date", 250, 185, 150, 22, gContent, fHeader);
    DatePicker(250, 215, 180, gContent, ID_REPORT_FROM);

    Label("To Date", 250, 275, 150, 22, gContent, fHeader);
    DatePicker(250, 305, 180, gContent, ID_REPORT_TO);

    SetDefaultReportDateRange();

    Btn("Generate", 250, 370, 180, 40, gContent, ID_REPORT_GENERATE);
    Btn("Export", 250, 430, 180, 40, gContent, ID_REPORT_EXPORT);

    LoadReportData();

    gReportChart = C(
        "ReportChart",
        "",
        0,
        470,
        80,
        560,
        460,
        gContent,
        ID_REPORT_CHART
    );

    InvalidateRect(gReportChart, NULL, TRUE);
    UpdateWindow(gReportChart);
}

void SetDefaultReportDateRange() {
    HWND combo = GetDlgItem(gContent, ID_REPORT_TYPE);
    int selected = (int)SendMessage(combo, CB_GETCURSEL, 0, 0);

    string minQuery;
    string maxQuery;

    if (selected == 0) {
        minQuery = "SELECT NVL(TO_CHAR(MIN(VIOLATION_DATE),'DD/MM/YYYY'), TO_CHAR(SYSDATE,'DD/MM/YYYY')) FROM VIOLATION";
        maxQuery = "SELECT NVL(TO_CHAR(MAX(VIOLATION_DATE),'DD/MM/YYYY'), TO_CHAR(SYSDATE,'DD/MM/YYYY')) FROM VIOLATION";
    }
    else if (selected == 1) {
        minQuery = "SELECT NVL(TO_CHAR(MIN(DUE_DATE),'DD/MM/YYYY'), TO_CHAR(SYSDATE,'DD/MM/YYYY')) FROM FINE";
        maxQuery = "SELECT NVL(TO_CHAR(MAX(DUE_DATE),'DD/MM/YYYY'), TO_CHAR(SYSDATE,'DD/MM/YYYY')) FROM FINE";
    }
    else {
        minQuery = "SELECT NVL(TO_CHAR(MIN(PAYMENT_DATE),'DD/MM/YYYY'), TO_CHAR(SYSDATE,'DD/MM/YYYY')) FROM PAYMENT";
        maxQuery = "SELECT NVL(TO_CHAR(MAX(PAYMENT_DATE),'DD/MM/YYYY'), TO_CHAR(SYSDATE,'DD/MM/YYYY')) FROM PAYMENT";
    }

    string minDate = Scalar(minQuery);
    string maxDate = Scalar(maxQuery);

    SetDatePickerFromString(ID_REPORT_FROM, minDate);
    SetDatePickerFromString(ID_REPORT_TO, maxDate);
}

// ================= Drawing =================
void PaintMain(HWND h) {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(h, &ps);
    RECT rc; GetClientRect(h, &rc);

    HBRUSH bg = CreateSolidBrush(C_BG);
    FillRect(dc, &rc, bg); DeleteObject(bg);

    RECT side = {0, 0, 220, rc.bottom};
    HBRUSH sb = CreateSolidBrush(C_DARK);
    FillRect(dc, &side, sb); DeleteObject(sb);

    RECT top = {220, 0, rc.right, 60};
    HBRUSH tb = CreateSolidBrush(C_WHITE);
    FillRect(dc, &top, tb); DeleteObject(tb);

    HPEN line = CreatePen(PS_SOLID, 1, C_BORDER);
    HPEN old = (HPEN)SelectObject(dc, line);
    MoveToEx(dc, 220, 60, NULL); LineTo(dc, rc.right, 60);
    MoveToEx(dc, 220, 0, NULL); LineTo(dc, 220, rc.bottom);
    SelectObject(dc, old); DeleteObject(line);

    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(255,255,255));
    SelectObject(dc, fHeader);
    TextOut(dc, 55, 35, "Welcome,", 8);
    TextOut(dc, 55, 60, "Admin", 5);

    SetTextColor(dc, RGB(30, 35, 45));
    SelectObject(dc, fSmall);
    time_t t = time(0);
    tm* now = localtime(&t);
    char dateBuf[128];
    strftime(dateBuf, sizeof(dateBuf), "%A, %d %B %Y", now);
    TextOut(dc, rc.right - 285, 22, dateBuf, (int)strlen(dateBuf));

    EndPaint(h, &ps);
}

void PaintLogin(HWND h) {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(h, &ps);

    RECT rc;
    GetClientRect(h, &rc);

    // Background
    HBRUSH bg = CreateSolidBrush(RGB(7, 24, 49));
    FillRect(dc, &rc, bg);
    DeleteObject(bg);

    // Bottom accent strip
    RECT accent = { 0, rc.bottom - 95, rc.right, rc.bottom };
    HBRUSH accentBrush = CreateSolidBrush(RGB(213, 84, 15));
    FillRect(dc, &accent, accentBrush);
    DeleteObject(accentBrush);

    // Login card shadow
    RECT shadow = { 118, 205, 402, 440 };
    HBRUSH shadowBrush = CreateSolidBrush(RGB(4, 15, 30));
    HPEN shadowPen = CreatePen(PS_SOLID, 1, RGB(4, 15, 30));
    SelectObject(dc, shadowBrush);
    SelectObject(dc, shadowPen);
    RoundRect(dc, shadow.left + 6, shadow.top + 6, shadow.right + 6, shadow.bottom + 6, 14, 14);
    DeleteObject(shadowBrush);
    DeleteObject(shadowPen);

    // Login card
    RECT card = { 118, 205, 402, 440 };
    HBRUSH cardBrush = CreateSolidBrush(RGB(255, 255, 255));
    HPEN cardPen = CreatePen(PS_SOLID, 1, RGB(230, 235, 242));
    SelectObject(dc, cardBrush);
    SelectObject(dc, cardPen);
    RoundRect(dc, card.left, card.top, card.right, card.bottom, 14, 14);
    DeleteObject(cardBrush);
    DeleteObject(cardPen);

    // Title text
    SetBkMode(dc, TRANSPARENT);

    SetTextColor(dc, RGB(255, 255, 255));
    SelectObject(dc, fTitle);

    RECT title = { 40, 65, rc.right - 40, 105 };
    DrawText(dc, "SMART TRAFFIC", -1, &title, DT_CENTER | DT_SINGLELINE);

    SelectObject(dc, fHeader);

    RECT subtitle = { 40, 115, rc.right - 40, 145 };
    DrawText(dc, "VIOLATION MANAGEMENT SYSTEM", -1, &subtitle, DT_CENTER | DT_SINGLELINE);

    // Small tagline
    SelectObject(dc, fSmall);
    SetTextColor(dc, RGB(200, 215, 235));

    RECT tagline = { 40, 150, rc.right - 40, 178 };
    DrawText(dc, "Secure traffic records, fines, payments and reporting", -1, &tagline, DT_CENTER | DT_SINGLELINE);

    // Footer
    SetTextColor(dc, RGB(255, 255, 255));
    RECT foot = { 0, rc.bottom - 55, rc.right, rc.bottom - 25 };
    DrawText(dc, "© 2026 Smart Traffic System. All Rights Reserved", -1, &foot, DT_CENTER | DT_SINGLELINE);

    EndPaint(h, &ps);
}

void DrawOwnerButton(LPDRAWITEMSTRUCT dis) {
    string text;
    char buf[128];
    GetWindowText(dis->hwndItem, buf, 128);
    text = buf;

    COLORREF bg = RGB(240, 243, 247), fg = RGB(25,35,48), border = RGB(210,216,224);
    int id = (int)dis->CtlID;

    if (id >= ID_SIDEBAR_BASE && id < ID_SIDEBAR_BASE + 10) {
        bg = (id == ID_SIDEBAR_BASE + gModule) ? C_BLUE : C_DARK;
        fg = RGB(255,255,255);
        border = C_DARK;
        if (id == ID_SIDEBAR_BASE + 9) fg = RGB(255,90,90);
    } 
    else if (id == ID_LOGIN_BTN) {
        bg = RGB(17, 101, 218);
        fg = RGB(255, 255, 255);
        border = RGB(17, 101, 218);
    }
    else if (id == ID_BTN_SAVE) { bg = C_GREEN; fg = RGB(255,255,255); border = C_GREEN; }
    else if (id == ID_BTN_DELETE) { bg = C_RED; fg = RGB(255,255,255); border = C_RED; }
    else if (id >= ID_QUICK_BASE) { bg = RGB(255,255,255); fg = C_TEXT; border = C_BORDER; }

    HBRUSH br = CreateSolidBrush(bg);
    HPEN pn = CreatePen(PS_SOLID, 1, border);
    SelectObject(dis->hDC, br); SelectObject(dis->hDC, pn);
    RoundRect(dis->hDC, dis->rcItem.left, dis->rcItem.top, dis->rcItem.right, dis->rcItem.bottom, 8, 8);
    DeleteObject(br); DeleteObject(pn);

    SetBkMode(dis->hDC, TRANSPARENT);
    SetTextColor(dis->hDC, fg);
    SelectObject(dis->hDC, fNormal);
    DrawText(dis->hDC, text.c_str(), -1, (RECT*)&dis->rcItem, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

// ================= Window Procedures =================
LRESULT CALLBACK LoginProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        gLogin = h;

        Label("Login", 145, 230, 150, 24, h, fHeader);

        Label("Username", 145, 270, 120, 20, h, fSmall);
        Input(145, 292, 230, h, ID_LOGIN_USER, "TRAFFIC_DB");

        Label("Password", 145, 330, 120, 20, h, fSmall);
        HWND p = Input(145, 352, 230, h, ID_LOGIN_PASS, "");
        SendMessage(p, EM_SETPASSWORDCHAR, '*', 0);

        Btn("LOGIN", 145, 400, 230, 38, h, ID_LOGIN_BTN);

        break;
    }
    case WM_PAINT: PaintLogin(h); return 0;
    case WM_CTLCOLORSTATIC: {
        HDC dc = (HDC)wp;
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(25,35,48));
        return (LRESULT)GetStockObject(NULL_BRUSH);
    }
    case WM_DRAWITEM: DrawOwnerButton((LPDRAWITEMSTRUCT)lp); return TRUE;
    case WM_COMMAND:
        if (LOWORD(wp) == ID_LOGIN_BTN) {
            char pass[256]; GetDlgItemText(h, ID_LOGIN_PASS, pass, 256);
            gPassword = pass;
            if (gPassword.empty()) gPassword = DB_PASS_PLACEHOLDER;
            if (ConnectDB(gPassword)) {
                DestroyWindow(h);
                ShowWindow(gMain, SW_SHOW);
                Dashboard();
            } else {
                Msg(h, "Oracle connection failed. Check ODBC DSN, username, and password.", "Connection Error", MB_ICONERROR);
            }
        }
        break;
    case WM_CLOSE: PostQuitMessage(0); break;
    }
    return DefWindowProc(h, msg, wp, lp);
}

LRESULT CALLBACK MainProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        const char* items[] = {"Dashboard", "Drivers", "Vehicles", "Cameras", "Violation Type", "Violations", "Fines", "Payments", "Reports", "Logout"};
        for (int i = 0; i < 10; i++) Btn(items[i], 18, 105 + i * 43, 185, 33, h, ID_SIDEBAR_BASE + i);
        gTitle = C("STATIC", "Dashboard", 0, 250, 18, 450, 35, h);
        Font(gTitle, fTitle);
        gContent = h;
        break;
    }
    case WM_PAINT: PaintMain(h); return 0;
    case WM_CTLCOLORSTATIC: {
        HDC dc = (HDC)wp;
        HWND ctrl = (HWND)lp;
        if (ctrl == gTitle) {
            SetTextColor(dc, C_TEXT);
            SetBkMode(dc, TRANSPARENT);
            return (LRESULT)GetStockObject(NULL_BRUSH);
        }
        SetTextColor(dc, C_TEXT);
        SetBkMode(dc, TRANSPARENT);
        return (LRESULT)GetStockObject(NULL_BRUSH);
    }
    case WM_DRAWITEM: DrawOwnerButton((LPDRAWITEMSTRUCT)lp); return TRUE;
    case WM_COMMAND: {
        int id = LOWORD(wp);

        if (id == ID_REPORT_TYPE && HIWORD(wp) == CBN_SELCHANGE) {
            SetDefaultReportDateRange();
        }
        else if (id == ID_BTN_SAVE) SaveModule();
        else if (id == ID_BTN_UPDATE) UpdateModule();
        else if (id == ID_BTN_VIEW) ViewModule();
        else if (id == ID_BTN_SEARCH) SearchModule();
        else if (id == ID_BTN_DELETE) DeleteModule();
        else if (id == ID_BTN_CLEAR) ClearInputs();
        else if (id == ID_REPORT_GENERATE) {
            GenerateReport();
        }
        else if (id == ID_REPORT_EXPORT) {
            ExportReport();
        }
        else if (id >= ID_QUICK_BASE && id < ID_QUICK_BASE + 9) {
            int m = id - ID_QUICK_BASE;

            if (m >= 1 && m <= 7) {
                ModuleUI(m);
            }
            else if (m == 8) {
                ReportUI();
            }
            else {
                Dashboard();
            }

            InvalidateRect(h, NULL, TRUE);
        }
        else if (id >= ID_SIDEBAR_BASE && id < ID_SIDEBAR_BASE + 10) {
            int m = id - ID_SIDEBAR_BASE;
            if (m == 0) Dashboard();
            else if (m == 8) ReportUI();
            else if (m == 9) PostQuitMessage(0);
            else ModuleUI(m);
            InvalidateRect(h, NULL, TRUE);
        }
        break;
    }
    case WM_DESTROY: PostQuitMessage(0); break;
    }
    return DefWindowProc(h, msg, wp, lp);
}

// ================= WinMain =================
int WINAPI WinMain(HINSTANCE hI, HINSTANCE, LPSTR, int nCmdShow) {
    gInst = hI;

    INITCOMMONCONTROLSEX ic = { sizeof(ic), ICC_LISTVIEW_CLASSES | ICC_DATE_CLASSES };
    InitCommonControlsEx(&ic);

    fTitle = CreateFont(24, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
    fHeader = CreateFont(17, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
    fNormal = CreateFont(14, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
    fSmall = CreateFont(12, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
    fBigNumber = CreateFont(28, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");

    WNDCLASS wc = {0};
    wc.hInstance = hI;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);

    wc.lpfnWndProc = MainProc;
    wc.lpszClassName = "SmartTrafficMain";
    if (!RegisterClass(&wc)) { MessageBox(NULL, "Main window class registration failed!", "Error", MB_OK | MB_ICONERROR); return 0; }

    wc.lpfnWndProc = LoginProc;
    wc.lpszClassName = "SmartTrafficLogin";
    if (!RegisterClass(&wc)) { MessageBox(NULL, "Login window class registration failed!", "Error", MB_OK | MB_ICONERROR); return 0; }

    wc.lpfnWndProc = CardProc;
    wc.lpszClassName = "SmartCard";
    wc.hbrBackground = (HBRUSH)GetStockObject(NULL_BRUSH);
    if (!RegisterClass(&wc)) { MessageBox(NULL, "Card class registration failed!", "Error", MB_OK | MB_ICONERROR); return 0; }

    wc.lpfnWndProc = ReportChartProc;
    wc.lpszClassName = "ReportChart";
    wc.hbrBackground = (HBRUSH)GetStockObject(NULL_BRUSH);
    if (!RegisterClass(&wc)) { MessageBox(NULL, "Report chart class registration failed!", "Error", MB_OK | MB_ICONERROR); return 0; }

    gMain = CreateWindow("SmartTrafficMain", "Smart Traffic Violation Management System", WS_OVERLAPPEDWINDOW, 40, 30, 1450, 680, NULL, NULL, hI, NULL);
    if (!gMain) { MessageBox(NULL, "Main window creation failed!", "Error", MB_OK | MB_ICONERROR); return 0; }

    HWND hLogin = CreateWindow(
        "SmartTrafficLogin",
        "Smart Traffic Violation Management System - Login",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        220,
        80,
        520,
        560,
        NULL,
        NULL,
        hI,
        NULL
    );
    if (!hLogin) { MessageBox(NULL, "Login window creation failed!", "Error", MB_OK | MB_ICONERROR); return 0; }

    ShowWindow(hLogin, nCmdShow);
    UpdateWindow(hLogin);

    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return 0;
}
