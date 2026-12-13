#include <windows.h>
LRESULT CALLBACK W(HWND h,UINT m,WPARAM w,LPARAM l){ if(m==WM_DESTROY) PostQuitMessage(0); return DefWindowProcW(h,m,w,l);}
int WINAPI WinMain(HINSTANCE hi,HINSTANCE,LPSTR,int){
    WNDCLASSW wc{}; wc.lpfnWndProc=W; wc.lpszClassName=L"C"; wc.hbrBackground=(HBRUSH)GetStockObject(WHITE_BRUSH);
    RegisterClassW(&wc);
    HWND hw=CreateWindowExW(0,L"C",L"\u4E2D\u56FD\u8C61\u68CB",WS_OVERLAPPEDWINDOW,100,100,500,400,0,0,hi,0);
    ShowWindow(hw,SW_SHOW);
    MSG m; while(GetMessageW(&m,0,0,0)>0){TranslateMessage(&m);DispatchMessageW(&m);}
    return 0;
}
