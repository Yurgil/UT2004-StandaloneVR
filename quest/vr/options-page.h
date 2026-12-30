// Query GUI2K4 only through XInterface. Keep the overlay off forms and dialogs.
extern "C" bool utOptionsPage(UViewport* vp){
    auto* gui=Cast<UGUIController>(vp->GUIController);
    if(!gui || !gui->ActivePage || gui->ContextMenu)return false;
    for(auto* type=gui->ActivePage->GetClass();type;type=type->GetSuperClass()){
        const TCHAR* name=type->GetName();
        if(!appStricmp(name,TEXT("UT2K4MainMenu")) ||
           !appStricmp(name,TEXT("UT2K4MidGameMenu")) ||
           !appStricmp(name,TEXT("UT2K4PlayerLoginMenu")) ||
           !appStricmp(name,TEXT("UT2K4DisconnectOptionPage")))return true;
    }
    return false;
}
