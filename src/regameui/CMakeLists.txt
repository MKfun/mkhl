add_sources(
        # base
        GameUI_Interface.cpp
        EngineInterface.h
        RocketMenu.cpp
        RocketMenu.h
        icvar.cpp
        icvar.h
        VGuiSystemModuleLoader.cpp
        VGuiSystemModuleLoader.h
        RocketBasePanel.cpp
        RocketBasePanel.h
        Sys_Utils.cpp
        Sys_Utils.h
        ModInfo.cpp
        ModInfo.h
        GameConsole.cpp
        GameConsole.h
        GameConsoleDialog.cpp
        GameConsoleDialog.h

        # controls
        CvarSlider.cpp
        KeyToggleCheckButton.cpp
        VControlsListPanel.cpp
        CvarToggleCheckButton.cpp
        LabeledCommandComboBox.cpp
        CvarNegateCheckButton.cpp
        CvarTextEntry.cpp

        # misc
        ../common/convar.cpp
        ../game/client/sdl_rt.cpp
        # options
        options/optionsdialog.cpp
        options/MultiplayerAdvancedDialog.cpp
        options/OptionsSubAdvanced.cpp
        options/OptionsSubAudio.cpp
        options/OptionsSubKeyboard.cpp
        options/OptionsSubMouse.cpp
        options/OptionsSubMultiplayer.cpp
        options/OptionsSubVideo.cpp
        options/OptionsSubVoice.cpp

        ScriptObject.cpp
        ScriptObject.h
        createmultiplayer/CreateMultiplayerGameDialog.cpp
        createmultiplayer/CreateMultiplayerGameDialog.h
        createmultiplayer/CreateMultiplayerGameGameplayPage.cpp
        createmultiplayer/CreateMultiplayerGameGameplayPage.h
        createmultiplayer/CreateMultiplayerGameServerPage.cpp
        createmultiplayer/CreateMultiplayerGameServerPage.h

        NewGameDialog.cpp
        NewGameDialog.h
        LoadGameDialog.cpp
        LoadGameDialog.h
        SaveGameDialog.cpp
        SaveGameDialog.h

        LoadingDialog.cpp
        LoadingDialog.h

        menuitems/gamemenuitem.cpp
        menuitems/gamemenuitem.h
        menuitems/gameuimenubutton.cpp
        menuitems/gameuimenubutton.h
        serverconnectpanel.cpp
        serverconnectpanel.h

        RunGameEngine.cpp
        IRunGameEngine.h
)
