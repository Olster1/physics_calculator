void initFont(GameState *gameState) {
    gameState->mainFont = initFontAtlas(global_Roboto_Regular_ttf);
}

void runCalculator(GameState *gameState, bool addSemiColor = true) {

    char *codeToRun = easy_createString_printf(&globalPerClearSessionArena, "%s%s",  gameState->settingsToSave.code, gameState->stringBuffer.string);
    if(addSemiColor) {
        codeToRun = easy_createString_printf(&globalPerClearSessionArena, "%s%s",  codeToRun, "\n");
    }

    gameState->currentCompilerError = 0;

    char *error = compileToByteCode(codeToRun, &gameState->operations, &gameState->calculatorLinesParent);

    if(!error) {
        VmMachineState machineState  = initVmMachineState(gameState->settingsToSave.startUseRadians);
        runCode(&machineState, gameState, &gameState->operations);
        gameState->settingsToSave.code = codeToRun;
        //NOTE: Add string to history
        CalculatorLine *c = &gameState->calculatorLinesParent.calculatorLines[gameState->calculatorLinesParent.calculatorLineCount - 1];
        gameState->bufferHistory.push({.input = easy_createString_printf(&globalLongTermArena, "%s", c->in), .output = easy_createString_printf(&globalLongTermArena, "%s", c->out)});

        gameState->historyAt = gameState->bufferHistory.count;
        clearStringBuffer(&gameState->stringBuffer);
        saveSettingsFile(&gameState->settingsToSave);
    } else {
        gameState->currentCompilerError = easy_createString_printf(&globalPerVmRunLifetime, "%s", error);
    }
}

void initGameState(GameState *gameState, BackendRenderer *backendRenderer) {
    gameState->initialized = true;

    gameState->renderer.shaders = &backendRenderer->shaders;

    gameState->exePath = platform_getExeBasePath();
    
// #if DEBUG
//     gameState->textureAtlas = readTextureAtlas("./assets/texture_atlas.json", "./assets/texture_atlas.png");
// #else 
//     char *j = easy_createString_printf(&globalPerFrameArena, "%s/../Resources/texture_atlas.json", gameState->exePath);
//     char *a = easy_createString_printf(&globalPerFrameArena, "%s/../Resources/texture_atlas.png", gameState->exePath);
//     gameState->textureAtlas = readTextureAtlas(j, a);
// #endif
    initFont(gameState);
    loadImages(&gameState->imageFiles);


    LoadSettingsFileResult loadResult = loadSettingsFile(&gameState->settingsToSave);
    gameState->settingsToSave = loadResult.settingsToSave;
    platform_setWindowSize(gameState->settingsToSave.windowX, gameState->settingsToSave.windowY);
    platform_setWindowPos(gameState->settingsToSave.windowPosX, gameState->settingsToSave.windowPosY);

    gameState->colorPallettes = init_color_palettes();
    gameState->colorPallette = &gameState->colorPallettes.pallettes[gameState->settingsToSave.themeIndex];
    stringBuffer_init(&gameState->stringBuffer);

    gameState->bufferHistory = List<BufferHistory>::init(&globalLongTermArena);

    gameState->compilerFunctionCalls = initFunctionCalls(&globalLongTermArena);
    {
        InterpreterFunction func = InterpreterFunction::init({ .type = OP_CODE_NONE });
        func.isConstant = true;
        gameState->compilerFunctionCalls.addFunctionCall("clear", func, "Clear your calculator to get a fresh start");
        gameState->compilerFunctionCalls.addFunctionCall("g", func, "Gravity constant on Earth in m/s. Equates to 9.807.");
        gameState->compilerFunctionCalls.addFunctionCall("half_g", func, "Half the gravity constant in m/s. Equates to 4.9035.");
        gameState->compilerFunctionCalls.addFunctionCall("pi", func, "Pi constant. Equates to 3.14159265358979.");
        gameState->compilerFunctionCalls.addFunctionCall("phi", func, "Phi constant. Equates to 1.61803398874989.");
        gameState->compilerFunctionCalls.addFunctionCall("c", func, "Speed of light constant in m/s. Equates to 299792458.");
        gameState->compilerFunctionCalls.addFunctionCall("e", func, "Euler's constant. Equates to 2.71828182845904.");
        gameState->compilerFunctionCalls.addFunctionCall("tau", func, "Tau constant or 2*pi. Equates to 6.283185307.");
    }
    

    //NOTE: Run the calculator if there was code save from previous session
    if(easyString_getSizeInBytes_utf8(gameState->settingsToSave.code) > 0) {
        runCalculator(gameState, false);
    }


#if UNIT_TESTS_ON
    DEBUG_MapTests(&globalPerFrameArena);
    runLanguageUnitTests(gameState);
#endif

}

GameState *allocateGameState(BackendRenderer *backendRenderer) {
    GameState * result = pushStruct(&globalLongTermArena, GameState);
    initGameState(result, backendRenderer);
    return result;

}