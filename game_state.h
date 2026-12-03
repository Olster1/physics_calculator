enum InteractionMode {
    INTERACTION_MODE_DEFAULT,
    INTERACTION_MODE_PICK_THEME,
    INTERACTION_MODE_INBUILT_FUNCTIONS,
};

struct BufferHistory {
    char *input;
    char *output;
};

struct GameState {
    bool initialized;

    InteractionMode mode;

    float aspectRatioWindow_y_over_x;
    Renderer renderer;

    // TextureAtlas textureAtlas;

    int functionCatalogAt;
    float functionCallsOffset;
    CompilerFunctionCalls compilerFunctionCalls;

    float2 scrollWheelDelta;
    char *currentCompilerError;

    char *exePath;

    ByteCodeOperations operations;
    int historyAt;
    List<BufferHistory> bufferHistory; //NOTE: Strings users have entered already which last the lifetime of the program

    EasyUi_State uiState;

    StringBuffer stringBuffer;
    bool enterPressed;

    StringBuffer *strBufferFreeList;
    float2 bufferOffset;

    CalculatorLines calculatorLinesParent;

    SettingsToSave settingsToSave;

    float2 mouseP_screenSpace;
    float2 mouseP_01;
    MouseKeyState mouseBtn[MOUSE_BUTTON_TYPE_COUNT];

    float dt;
    Font mainFont;

    ImageFiles imageFiles;

    Camera camera;

    Color_Palettes colorPallettes;
    Editor_Color_Palette *colorPallette;

    //NOTE: Used so the main loop knows to keep rendering frames if an animation is running and don't go to sleep
    bool animationIsRunning;
};


void clearCalculatorBuffer(GameState *gameState) {
    refreshVmMemoryArena();
    refreshPerClearSessionArena();
    gameState->operations.clear();
    gameState->calculatorLinesParent.calculatorLineCount = 0;
    gameState->settingsToSave.startUseRadians = gameState->settingsToSave.useRadians;
    //NOTE: This string is stored int the per clear session arena so is free now
    gameState->settingsToSave.code = getInbuiltStructCode();

    saveSettingsFile(&gameState->settingsToSave);
}