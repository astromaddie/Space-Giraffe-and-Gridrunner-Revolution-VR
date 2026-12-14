// The retail game opens its language picker before creating a graphics device.
// Only answer the named button in this specific dialog. Shift keeps the picker.
decltype(&DialogBoxParamA) realDialog=nullptr;
DLGPROC originalLanguageProc=nullptr;
INT_PTR CALLBACK languageProc(HWND dlg,UINT msg,WPARAM w,LPARAM l){
    auto result=originalLanguageProc(dlg,msg,w,l);
    if(msg!=WM_INITDIALOG)return result;
    char caption[128]{};
    GetWindowTextA(dlg,caption,sizeof caption);
    Log("Startup dialog %s\n",caption);
    if(strcmp(caption,"Choose Your Language"))return result;
    for(HWND c=GetWindow(dlg,GW_CHILD);c;c=GetWindow(c,GW_HWNDNEXT)){
        char text[80]{},cls[32]{};
        GetWindowTextA(c,text,sizeof text);
        GetClassNameA(c,cls,sizeof cls);
        if(!_stricmp(cls,"Button") && (!_stricmp(text,"English") || !_stricmp(text,"&English"))){
            PostMessageA(dlg,WM_COMMAND,MAKEWPARAM(GetDlgCtrlID(c),BN_CLICKED),LPARAM(c));
            break;
        }
    }
    return result;
}
INT_PTR WINAPI languageDialog(HINSTANCE app,LPCSTR name,HWND parent,DLGPROC proc,LPARAM param){
    if(!proc || originalLanguageProc || (GetAsyncKeyState(VK_SHIFT)&0x8000))
        return realDialog(app,name,parent,proc,param);
    originalLanguageProc=proc;
    auto result=realDialog(app,name,parent,languageProc,param);
    originalLanguageProc=nullptr;
    return result;
}
