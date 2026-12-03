#define AST_TYPE_CHECKTYPE(FUNC) \
FUNC(AST_VARIABLE_NONE) \
FUNC(AST_VARIABLE_NUMBER) \
FUNC(AST_VARIABLE_U64) \
FUNC(AST_VARIABLE_STRING) \
FUNC(AST_VARIABLE_BOOLEAN) \
FUNC(AST_VARIABLE_RECORD) \

typedef enum {
    AST_TYPE_CHECKTYPE(ENUM)
} AstVariableType;

static char *AstVariableTypeStrings[] = { "none", "number", "u64", "string", "boolean", "record" };

enum TypeCheckExpressionFlags {
    TYPE_CHECK_MEMBER_ACCESS = 1 << 0,
    TYPE_CHECK_WRITE = 1 << 1,
};

struct TypeCheckerType {
    AstVariableType type;
    char *name; //NOTE: Could be a ast record (struct/class etc.)
    int count; //NOTE: If more than 1 it's an array type
    bool isArray; //NOTE: To differentiate between an array of size 1 and plain 1 variable
};

struct AstVariable {
    TypeCheckerType type;
    char *name;

    AstVariable *next;
};

enum InterpreterFunctionFlags {
    INTERP_FUNCTION_VARIABLE_LENGTH = 1 << 0,
};

struct AstMember {
    TypeCheckerType type;
    char *name;
    u64 byteOffset;
    AstExpression *expression;

    static AstMember init(char *name, TypeCheckerType type, u64 byteOffset, AstExpression *expression) {
        AstMember result = {};

        result.type = type;
        result.name = name;
        result.byteOffset = byteOffset;
        result.expression = expression;

        return result;
    }
};

struct AstRecord {
    char *name;
    List<AstMember> members;
    u64 totalSize;

    static AstRecord init(char *name) {
        AstRecord result = {};
        result.name = name;
        result.members = List<AstMember>::init(&globalPerFrameArena);
        return result;
    }
};

struct InterpreterFunction{
    VmOperation operation;

    u64 flags;
    List<TypeCheckerType> arguments;
    TypeCheckerType returnArgument;

    bool isConstant; //NOTE: Used by the function descriptions to not add brackets when you add it via the helper command pallette

    static InterpreterFunction init(VmOperation operation, u64 flags = 0) {
        InterpreterFunction result = {};

        result.flags = flags;
        result.operation = operation;
        result.arguments = List<TypeCheckerType>::init(&globalPerFrameArena);

        return result;
    }

    void pushArgument(TypeCheckerType type) {
        arguments.push(type);
    }
    void setReturnType(TypeCheckerType type) {
        returnArgument = type;
    }

    //NOTE: Functions can be overloaded i.e. different arguments or return types. If something is overloaded we store the next function on the pointer
    //      This probably would be slow if the user had lots and lots of overloaded functions but most functions aren't overloaded
    InterpreterFunction *overloadFunctions;
};

struct AstScope {
    AstVariable *variables[MAX_VARIABLE_MAP_SIZE]; //NOTE: Nodes pushed onto per frame arena
};

struct ByteCodeOperations {
    u8 *operations;
    u64 totalSize;
    u64 writeAt;

    void clear() {
        operations = 0;
        totalSize = 0;
        writeAt = 0;
    }

    // Ensures there is enough space for 'size' additional bytes
    void ensureCapacity(u64 size) {
        if (!operations) {
            totalSize = Kilobytes(1);
            // Ensure we allocate at least as much as requested
            if (totalSize < size) totalSize = size;
            operations = (u8 *)pushSize(&globalPerFrameArena, totalSize);
        }
        else if (writeAt + size > totalSize) {
            u64 oldSize = totalSize;
            // Double the size or take the required size, whichever is larger
            totalSize = (oldSize * 2) > (writeAt + size) ? (oldSize * 2) : (writeAt + size);

            u8 *newOperations = (u8 *)pushSize(&globalPerFrameArena, totalSize);

            // Copy existing data to the new allocation
            for (u64 i = 0; i < writeAt; ++i) {
                newOperations[i] = operations[i];
            }

            operations = newOperations;
            // Note: We don't free 'operations' because it lives in the Arena
        }
    }

    // Pushes a single VmOperation
    void push(VmOperation operation) {
        u64 size = sizeof(VmOperation);
        ensureCapacity(size);

        *(VmOperation *)(operations + writeAt) = operation;
        writeAt += size;
    }

    // Pushes arbitrary memory (e.g., immediate values, strings, or raw bytes)
    void pushData(void *data, u64 size) {
        if (size == 0) return;
        ensureCapacity(size);

        u8 *source = (u8 *)data;
        for (u64 i = 0; i < size; ++i) {
            operations[writeAt + i] = source[i];
        }

        writeAt += size;
    }
};

struct CompilerState {
    u64 flags;

    ExpressionParser parser;

    AstRecord *record; //NOTE: Current record being declared
    List<AstScope> scopes;

    Map<char *, InterpreterFunction> functionCalls;
    Map<char *, AstRecord> records;

    int calculatorLineAt;

    ByteCodeOperations *operations;
};

u64 ast_getTypeSize(CompilerState *state, TypeCheckerType type) {
    u64 result = 0;
    if(type.type != AST_VARIABLE_RECORD) {
        result = 8;
    } else if(type.name){
        AstRecord *record = state->records.get(type.name);
        if(record) {
            result = record->totalSize;
        }
    }
    return result;
}

struct FunctionNameAndDescription {
    char *name;
    char *description;
};

struct CompilerFunctionCalls {
    Map<char *, InterpreterFunction> functionCalls;
    List<FunctionNameAndDescription> functionCallNames;

    void init(Arena *arena) {
        functionCalls = Map<char *, InterpreterFunction>::init(arena);
        functionCallNames = List<FunctionNameAndDescription>::init(arena, 32);
    }

    void addFunctionCall(char *name, InterpreterFunction func, char *description) {
        functionCalls.insert(name, func);
        FunctionNameAndDescription n = {};
        n.name = name;
        n.description = description;
        functionCallNames.push(n);
    }
};

CompilerFunctionCalls initFunctionCalls(Arena *arena) {
    CompilerFunctionCalls state_ = {};
    CompilerFunctionCalls *state = &state_;

    state->init(arena);

    {
        InterpreterFunction func = InterpreterFunction::init({ .type = OP_CODE_QUADRATIC });
        func.pushArgument({.type = AST_VARIABLE_NUMBER, .count = 1});
        func.pushArgument({.type = AST_VARIABLE_NUMBER, .count = 1});
        func.pushArgument({.type = AST_VARIABLE_NUMBER, .count = 1});
        func.setReturnType({.type = AST_VARIABLE_NUMBER, .count = 2, .isArray = true});
        state->addFunctionCall("quad", func, "Solve a quadratic forumla using the a, b & c method.");
    }
    {
        InterpreterFunction func = InterpreterFunction::init({ .type = OP_CODE_PRINT_AS_COLOR });
        func.pushArgument({.type = AST_VARIABLE_NUMBER, .count = 1});
        func.setReturnType({.type = AST_VARIABLE_NUMBER, .count = 1});
        state->addFunctionCall("colorHex", func, "See a color from a hex code");
    }

    {
        InterpreterFunction func = InterpreterFunction::init({ .type = OP_CODE_SIN });
        func.pushArgument({.type = AST_VARIABLE_NUMBER, .count = 1});
        func.setReturnType({.type = AST_VARIABLE_NUMBER, .count = 1});
        state->addFunctionCall("sin", func, "Sin function");
    }
    {
        InterpreterFunction func = InterpreterFunction::init({ .type = OP_CODE_COS });
        func.pushArgument({.type = AST_VARIABLE_NUMBER, .count = 1});
        func.setReturnType({.type = AST_VARIABLE_NUMBER, .count = 1});
        state->addFunctionCall("cos", func, "Cos function");
    }
    {
        InterpreterFunction func = InterpreterFunction::init({ .type = OP_CODE_TAN });
        func.pushArgument({.type = AST_VARIABLE_NUMBER, .count = 1});
        func.setReturnType({.type = AST_VARIABLE_NUMBER, .count = 1});
        state->addFunctionCall("tan", func, "Tan function");
    }
    {
        InterpreterFunction func = InterpreterFunction::init({ .type = OP_CODE_ARCSIN });
        func.pushArgument({.type = AST_VARIABLE_NUMBER, .count = 1});
        func.setReturnType({.type = AST_VARIABLE_NUMBER, .count = 1});
        state->addFunctionCall("asin", func, "Arc Sin function");
    }
    {
        InterpreterFunction func = InterpreterFunction::init({ .type = OP_CODE_ARCCOS });
        func.pushArgument({.type = AST_VARIABLE_NUMBER, .count = 1});
        func.setReturnType({.type = AST_VARIABLE_NUMBER, .count = 1});
        state->addFunctionCall("acos", func, "Arc Cos function");
    }
    {
        InterpreterFunction func = InterpreterFunction::init({ .type = OP_CODE_ARCTAN });
        func.pushArgument({.type = AST_VARIABLE_NUMBER, .count = 1});
        func.setReturnType({.type = AST_VARIABLE_NUMBER, .count = 1});
        state->addFunctionCall("atan", func, "Arc Tan function");
    }
    {
        InterpreterFunction func = InterpreterFunction::init({ .type = OP_CODE_ARCTAN2 });
        func.pushArgument({.type = AST_VARIABLE_NUMBER, .count = 1});
        func.pushArgument({.type = AST_VARIABLE_NUMBER, .count = 1});
        func.setReturnType({.type = AST_VARIABLE_NUMBER, .count = 1});
        state->addFunctionCall("atan2", func, "Arc Tan function but taking y & x coordinate");
    }
    {
        InterpreterFunction func = InterpreterFunction::init({ .type = OP_CODE_SQR });
        func.pushArgument({.type = AST_VARIABLE_NUMBER, .count = 1});
        func.setReturnType({.type = AST_VARIABLE_NUMBER, .count = 1});
        state->addFunctionCall("sqr", func, "Square an expression");
    }
    {
        InterpreterFunction func = InterpreterFunction::init({ .type = OP_CODE_PRINT_AS_BINARY });
        func.pushArgument({.type = AST_VARIABLE_NUMBER, .count = 1});
        func.setReturnType({.type = AST_VARIABLE_U64, .count = 1});

        //NOTE: Overloaded
        InterpreterFunction *func2 = pushStruct(&globalPerFrameArena, InterpreterFunction);
        *func2 = InterpreterFunction::init({ .type = OP_CODE_PRINT_AS_BINARY });
        func2->pushArgument({.type = AST_VARIABLE_U64, .count = 1});
        func2->setReturnType({.type = AST_VARIABLE_U64, .count = 1});
        func.overloadFunctions = func2;

        state->addFunctionCall("binary", func, "Print number as binary");
    }
    {
        InterpreterFunction func = InterpreterFunction::init({ .type = OP_CODE_PRINT_AS_HEXADECIMAL });
        func.pushArgument({.type = AST_VARIABLE_NUMBER, .count = 1});
        func.setReturnType({.type = AST_VARIABLE_U64, .count = 1});

        //NOTE: Overloaded
        InterpreterFunction *func2 = pushStruct(&globalPerFrameArena, InterpreterFunction);
        *func2 = InterpreterFunction::init({ .type = OP_CODE_PRINT_AS_HEXADECIMAL });
        func2->pushArgument({.type = AST_VARIABLE_U64, .count = 1});
        func2->setReturnType({.type = AST_VARIABLE_U64, .count = 1});
        func.overloadFunctions = func2;

        state->addFunctionCall("hex", func, "Print number as hexadecimal");
    }
    {
        InterpreterFunction func = InterpreterFunction::init({ .type = OP_CODE_SQRT });
        func.pushArgument({.type = AST_VARIABLE_NUMBER, .count = 1});
        func.setReturnType({.type = AST_VARIABLE_NUMBER, .count = 1});
        state->addFunctionCall("sqrt", func, "Square root of an expression");
    }
    {
        InterpreterFunction func = InterpreterFunction::init({ .type = OP_CODE_MS_TO_KMH });
        func.pushArgument({.type = AST_VARIABLE_NUMBER, .count = 1});
        func.setReturnType({.type = AST_VARIABLE_NUMBER, .count = 1});
        state->addFunctionCall("ms_to_kmh", func, "Convert m/s to km/hr");
    }
    {
        InterpreterFunction func = InterpreterFunction::init({ .type = OP_CODE_KMH_TO_MS });
        func.pushArgument({.type = AST_VARIABLE_NUMBER, .count = 1});
        func.setReturnType({.type = AST_VARIABLE_NUMBER, .count = 1});
        state->addFunctionCall("kmh_to_ms", func, "Convert km/hr to m/s");
    }
    {
        InterpreterFunction func = InterpreterFunction::init({ .type = OP_CODE_DOT_PRODUCT });
        func.pushArgument({.type = AST_VARIABLE_NUMBER, .count = 2});
        func.pushArgument({.type = AST_VARIABLE_NUMBER, .count = 2});
        func.setReturnType({.type = AST_VARIABLE_NUMBER, .count = 1});

        //NOTE: Overloaded
        InterpreterFunction *func2 = pushStruct(&globalPerFrameArena, InterpreterFunction);
        *func2 = InterpreterFunction::init({ .type = OP_CODE_DOT_PRODUCT });
        func2->pushArgument({.type = AST_VARIABLE_NUMBER, .count = 3});
        func2->pushArgument({.type = AST_VARIABLE_NUMBER, .count = 3});
        func2->setReturnType({.type = AST_VARIABLE_NUMBER, .count = 1});
        func.overloadFunctions = func2;

        state->addFunctionCall("dot", func, "Dot Product of a vector2 or vector3");
    }
      {
        InterpreterFunction func = InterpreterFunction::init({ .type = OP_CODE_VECTOR_NORMALIZE });
        func.pushArgument({.type = AST_VARIABLE_NUMBER, .count = 2, .isArray = true});
        func.setReturnType({.type = AST_VARIABLE_NUMBER, .count = 2, .isArray = true});

        //NOTE: Overloaded
        InterpreterFunction *func2 = pushStruct(&globalPerFrameArena, InterpreterFunction);
        *func2 = InterpreterFunction::init({ .type = OP_CODE_VECTOR_NORMALIZE });
        func2->pushArgument({.type = AST_VARIABLE_NUMBER, .count = 3, .isArray = true});
        func2->setReturnType({.type = AST_VARIABLE_NUMBER, .count = 3, .isArray = true});
        func.overloadFunctions = func2;

        state->addFunctionCall("normalize", func, "Normalize a vector2 or vector3");
    }
    {
        InterpreterFunction func = InterpreterFunction::init({ .type = OP_CODE_CROSS_PRODUCT });
        func.pushArgument({.type = AST_VARIABLE_NUMBER, .count = 2});
        func.pushArgument({.type = AST_VARIABLE_NUMBER, .count = 2});
        func.setReturnType({.type = AST_VARIABLE_NUMBER, .count = 2, .isArray = true});

        //NOTE: Overloaded
        InterpreterFunction *func2 = pushStruct(&globalPerFrameArena, InterpreterFunction);
        *func2 = InterpreterFunction::init({ .type = OP_CODE_CROSS_PRODUCT });
        func2->pushArgument({.type = AST_VARIABLE_NUMBER, .count = 3});
        func2->pushArgument({.type = AST_VARIABLE_NUMBER, .count = 3});
        func2->setReturnType({.type = AST_VARIABLE_NUMBER, .count = 3, .isArray = true});
        func.overloadFunctions = func2;

        state->addFunctionCall("cross", func, "Cross product a vector2 or vector3");
    }

    {
        InterpreterFunction func = InterpreterFunction::init({ .type = OP_CODE_VECTOR_LENGTH });
        func.pushArgument({.type = AST_VARIABLE_NUMBER, .count = 2});
        func.setReturnType({.type = AST_VARIABLE_NUMBER, .count = 1});

        //NOTE: Overloaded
        InterpreterFunction *func2 = pushStruct(&globalPerFrameArena, InterpreterFunction);
        *func2 = InterpreterFunction::init({ .type = OP_CODE_VECTOR_LENGTH });
        func2->pushArgument({.type = AST_VARIABLE_NUMBER, .count = 3});
        func2->setReturnType({.type = AST_VARIABLE_NUMBER, .count = 1});
        func.overloadFunctions = func2;

        state->addFunctionCall("length", func, "Length a vector2 or vector3");
    }

    {
        InterpreterFunction func = InterpreterFunction::init({ .type = OP_CODE_SUMMATION });
        func.pushArgument({.type = AST_VARIABLE_NUMBER, .count = -1});
        func.setReturnType({.type = AST_VARIABLE_NUMBER, .count = 1});
        state->addFunctionCall("sum", func, "Sum a list of numbers");
    }

    state->addFunctionCall("set_radians", InterpreterFunction::init({ .type = OP_CODE_SET_RADIANS_MODE }), "Change to use radians for trig functions");
    state->addFunctionCall("set_degrees", InterpreterFunction::init({ .type = OP_CODE_SET_DEGREES_MODE }), "Change to use degrees for trig functions");

    return state_;

}

void initCompiler(CompilerState *state) {
    state->parser.error = 0;

    state->scopes = List<AstScope>::init(&globalPerFrameArena);
    //NOTE: Push Initial Scope onto the stack
    AstScope scope = {};
    state->scopes.push(scope);
    
    state->records = Map<char *, AstRecord>::init(&globalPerFrameArena);

    state->functionCalls = initFunctionCalls(&globalPerFrameArena).functionCalls;

}

void pushCompilerVariable(CompilerState *state, char *name, TypeCheckerType type) {
    AstVariable *var = pushStruct(&globalPerFrameArena, AstVariable);

    var->name = name;
    var->type = type;

    int index = getIndexForVariableMap(name);

    assert(state->scopes.count > 0);
    AstScope *currentScope = &state->scopes[state->scopes.count - 1];
    AstVariable **ptr = &currentScope->variables[index];
    while(*ptr) {
        ptr = &(*ptr)->next;
    }
    *ptr = var;
}


AstVariable *getCompilerVariable(CompilerState *state, char *name) {
    int index = getIndexForVariableMap(name);
    assert(state->scopes.count > 0);
    AstScope *currentScope = &state->scopes[state->scopes.count - 1];
    AstVariable *ptr = currentScope->variables[index];

    bool found = false;
    while(ptr && !found) {
        if(easyString_stringsMatch_nullTerminated(name, ptr->name)) {

            found = true;
            break;
        } else {
            ptr = ptr->next;
        }
    }
    return ptr;
}

TypeCheckerType typeCheckExpression(CompilerState *state, AstExpression *expression, u64 flags = 0);

TypeCheckerType typeCheckLiteralExpression(CompilerState *state, AstExpression *expression) {
    TypeCheckerType type = {};
    if(expression->token.type == TOKEN_INTEGER) {
        type = { .type = AST_VARIABLE_NUMBER, .count = 1 };
    } else if(expression->token.type == TOKEN_FLOAT) {
        type = { .type = AST_VARIABLE_NUMBER, .count = 1 };
    } else {
        assert(false);
    }
    return type;
}

AstMember *ast_getMemberType(List<AstMember> members, char *name) {
    AstMember *result = 0;
    for(int i = 0; i < members.count; ++i) {
        if(easyString_stringsMatch_nullTerminated(name, members[i].name)) {
            result = &members[i];
            break;
        }
    }
    return result;
}

void pushMemberRecord(CompilerState *state, AstRecord *record, char *name, TypeCheckerType type, AstExpression *expression) {
    AstMember member = AstMember::init(name, type, record->totalSize, expression);
    record->members.push(member);
    record->totalSize += ast_getTypeSize(state, type);
}


TypeCheckerType typeCheckArrayAccessExpression(CompilerState *state, AstExpression *expression) {
    TypeCheckerType resultType = {};
    assert(expression->right);

    //NOTE: member access have to be just one word
    assert(expression->left);
    if(expression->left->token.type != TOKEN_WORD) {
        state->parser.logError("Left hand operand must be a word.");
    }
    if(expression->left->type != AST_EXPRESSION_TYPE_NAMED) {
        state->parser.logError("Left hand operand must be a name.");
    }

    TypeCheckerType leftType = typeCheckExpression(state, expression->left);
    TypeCheckerType rightType = typeCheckExpression(state, expression->right);

    if(expression->left->type != AST_EXPRESSION_TYPE_NAMED) {
        state->parser.logError("Left hand operand must be a name.");
    }

    if(rightType.type != AST_VARIABLE_U64 && rightType.type != AST_VARIABLE_NUMBER) {
        state->parser.logError("Right hand operand must be number.");
    }

    resultType = leftType;
    //NOTE: Becuase it's an accessor it's a single value
    resultType.isArray = false;
    resultType.count = 1;
    resultType.name = nullTerminateArena(expression->left->token.at, expression->left->token.size, &globalPerFrameArena);;

    return resultType;
}

TypeCheckerType typeCheckMemberAccessExpression(CompilerState *state, AstExpression *expression) {
    TypeCheckerType resultType = {};
    assert(expression->right);
    if(expression->right->token.type != TOKEN_WORD) {
        state->parser.logError("Right hand operand must be a word.");
    }
    if(expression->right->type != AST_EXPRESSION_TYPE_NAMED) {
        state->parser.logError("Right hand operand must be a name.");
    }

    //NOTE: member access have to be just one word
    assert(expression->left);
    if(expression->left->token.type != TOKEN_WORD) {
        state->parser.logError("Left hand operand must be a word.");
    }
    if(expression->left->type != AST_EXPRESSION_TYPE_NAMED) {
        state->parser.logError("Left hand operand must be a name.");
    }

    TypeCheckerType leftType = typeCheckExpression(state, expression->left);
    TypeCheckerType rightType = typeCheckExpression(state, expression->right, TYPE_CHECK_MEMBER_ACCESS);

    if(leftType.type == AST_VARIABLE_RECORD) {
        List<AstMember> *members = &state->records.get(leftType.name)->members;

        if(!members) {
            state->parser.logError(easy_createString_printf(&globalPerFrameArena, "This record hasn't been declared: %s", leftType.name));
        } else {
          AstMember *rightMember = ast_getMemberType(*members, rightType.name);
          if(!rightMember) {
            state->parser.logError(easy_createString_printf(&globalPerFrameArena, "This record hasn't have a member called %s", rightType.name));
          } else {
            resultType = rightMember->type;
          }
        }
    } else {
        state->parser.logError("Member access does not exist for this variable.");
    }

    return resultType;
}

TypeCheckerType typeCheckAssignExpression(CompilerState *state, AstExpression *expression) {

    assert(expression->right);
    TypeCheckerType rightType = typeCheckExpression(state, expression->right);

    state->flags |= TYPE_CHECK_WRITE;
    TypeCheckerType leftType = typeCheckExpression(state, expression->left);
    state->flags ^= TYPE_CHECK_WRITE;

    //NOTE: assigns have to be just one word
    if(!expression->left) {
        state->parser.logError("Assign operator must have a left hand variable to assign to.");
    }

    char *name = leftType.name;
    assert(name);

    if(expression->left->type == AST_EXPRESSION_TYPE_ARRAY_ACCESS) {
        AstVariable *variable = getCompilerVariable(state, name);

        if(!variable) {
            state->parser.logError("Variable not declared. Variable must be declared as an array");
        } else if(!variable->type.isArray){
            state->parser.logError("To access an array index, the variable must be an array. ");
        }
    } else {
        if(expression->left->token.type != TOKEN_WORD && expression->left->type != AST_EXPRESSION_TYPE_MEMBER_ACCESS) {
            state->parser.logError("Must assign to a variable.");
        }
        if(expression->left->type != AST_EXPRESSION_TYPE_NAMED && expression->left->type != AST_EXPRESSION_TYPE_MEMBER_ACCESS) {
            state->parser.logError("Left hand operand must be a name.");
        }

        if(state->record) {
            //NOTE: Is a record defnition so we handle it differently
            AstMember *member = ast_getMemberType(state->record->members, name);

            if(!member) {
                // printf("Member not declared. Adding it now.\n");
                pushMemberRecord(state, state->record, name, rightType, expression->right);
                assert(ast_getMemberType(state->record->members, name));
            } else {
                state->parser.logError("Member already declared. You cannot add multiple members of the same name.");
            }

        } else {
            {
                AstVariable *variable = getCompilerVariable(state, name);

                if(!variable) {
                    // printf("Variable not declared. Adding it now.\n");
                    pushCompilerVariable(state, name, rightType);
                    assert(getCompilerVariable(state, name));
                } else if(variable->type.type != rightType.type) {
                    //NOTE: Check if the user is changing it's type
                    variable->type = rightType;
                } else if(variable->type.count != rightType.count) {
                    //NOTE: Check if the user is changing it's count
                    variable->type = rightType;
                }
            }
        }
    }

    return rightType;
}

void typeCheckBlockExpression(CompilerState *state, AstExpression *expression) {
    for(int i = 0; i < expression->arguments.count; ++i) {
       TypeCheckerType t = typeCheckExpression(state, expression->arguments[i]);
    }
}

TypeCheckerType typeCheckArrayExpression(CompilerState *state, AstExpression *expression) {
    TypeCheckerType result ={ .type = AST_VARIABLE_NUMBER, .count = expression->arguments.count, .isArray = true };
    for(int i = expression->arguments.count - 1; i >= 0 ; --i) {
        TypeCheckerType t = typeCheckExpression(state, expression->arguments[i]);
        if(t.type != AST_VARIABLE_NUMBER || t.count != 1) {
            state->parser.logError("Arguments of an array must be a number and not an array");
        }
    }
    return result;
}

TypeCheckerType typeCheckCallExpression(CompilerState *state, AstExpression *expression) {
    TypeCheckerType result = {};
    //NOTE: Functions have to be just one word
    assert(expression->left);
    assert(expression->left->token.type == TOKEN_WORD);
    assert(expression->left->type == AST_EXPRESSION_TYPE_NAMED);

    char *name = nullTerminateArena(expression->left->token.at, expression->left->token.size, &globalPerFrameArena);

    InterpreterFunction *functionType = state->functionCalls.get(name);

    if(!functionType) {
        AstRecord *record = state->records.get(name);
        if(!record) {
            state->parser.error = "Function or Struct not declared";
        } else {
            //TODO: This should just be treated as a function. Right now objects don't have a constructor
            TypeCheckerType type = {};
            type.name = record->name;
            type.type = AST_VARIABLE_RECORD;
            type.count = 1;
            result = type;
        }
    } else {
        bool foundMatch = false;
        char *errorToAssign = 0;
        while(functionType && !foundMatch) {
            result = functionType->returnArgument;
            bool functionMatches = true;

            if(functionType->arguments.count != expression->arguments.count) {
                char *extraS = "";
                if(functionType->arguments.count != 1) {
                    extraS = "s";
                }
                errorToAssign = easy_createString_printf(&globalPerFrameArena, "Expected %d argument%s, got %d.", functionType->arguments.count, extraS, expression->arguments.count);
                functionMatches = false;
            } else {
                for(int i = 0; i < expression->arguments.count; ++i) {
                    TypeCheckerType type = functionType->arguments[i];
                    TypeCheckerType t = typeCheckExpression(state, expression->arguments[i]);

                    bool countWrong = type.count != t.count;

                    if(type.count < 0) {
                        //NOTE: Expects an array as input so check that it is an array and is size bigger than zero
                        if(t.count == 0 || !t.isArray) {
                            errorToAssign = "Function expects an array";
                            functionMatches = false;
                        }
                        //NOTE: The function input type is variable length and there is actually at least one number in the return type array
                        countWrong = false;
                    }

                    if(type.type != t.type || countWrong) {
                        errorToAssign = easy_createString_printf(&globalPerFrameArena, "Expected type: '%s' of size %d, got type: '%s' of size %d at position %d", AstVariableTypeStrings[type.type], type.count,  AstVariableTypeStrings[t.type], t.count, i + 1);
                        functionMatches = false;
                    }
                }

            }
            if(functionMatches) {
                foundMatch = true;
            }

            functionType = functionType->overloadFunctions;
        }
        if(errorToAssign && !foundMatch) {
            state->parser.logError(errorToAssign);
        }
    }
    return result;
}

TypeCheckerType typeCheckPostfixExpression(CompilerState *state, AstExpression *expression) {
    TypeCheckerType result = {};
    switch(expression->token.type) {
        default: {
            assert(false);
        } break;
    }
    return result;
}

TypeCheckerType typeCheckPrefixExpression(CompilerState *state, AstExpression *expression) {
    TypeCheckerType result = {};
    if(expression->right) {
        result = typeCheckExpression(state, expression->right);
    }

    switch(expression->token.type) {
        case TOKEN_PLUS:
        case TOKEN_MINUS: {
            //NOTE: Negate operation
            if(result.type != AST_VARIABLE_NUMBER) {
                state->parser.logError("Can only negate, number types");
            }
            if(result.isArray) {
                state->parser.logError("You can't negate arrays");
            }
        } break;
        case TOKEN_U64_TYPE: {
            if(result.type != AST_VARIABLE_NUMBER) {
                state->parser.logError("Can only type cast number types");
            }
            if(result.isArray) {
                state->parser.logError("You can't typecast arrays");
            }
        } break;
        case TOKEN_OPEN_BRACKET: {
            //NOTE: Array declaration
            result = typeCheckArrayExpression(state, expression);
        } break;
        default: {
            // state->parser.logError("Can only negate number types");
            assert(false);
        } break;
    }
    return result;
}


TypeCheckerType typeCheckOperatorExpression(CompilerState *state, AstExpression *expression) {
    TypeCheckerType type = {};

    assert(expression->left);
    assert(expression->right);
    TypeCheckerType leftType = typeCheckExpression(state, expression->left);
    TypeCheckerType rightType = typeCheckExpression(state, expression->right);

    if(leftType.type != AST_VARIABLE_NUMBER) {
        state->parser.logError("Left Hand operand must be a number");
    } else if(rightType.type != AST_VARIABLE_NUMBER) {
        state->parser.logError("Right Hand operand must be a number");
    } else if(leftType.isArray) {
        state->parser.logError("Left Hand operand cant be an array");
    } else if(rightType.isArray) {
        state->parser.logError("Right Hand operand cant be an array");
    } else {
        switch(expression->token.type) {
            case TOKEN_PLUS:
            case TOKEN_MINUS:
            case TOKEN_ASTRIX:
            case TOKEN_FORWARD_SLASH:
            case TOKEN_FORWARD_SLASH_WITH_TILDE:
            case TOKEN_BIT_SHIFT_RIGHT:
            case TOKEN_BIT_SHIFT_LEFT:
            case TOKEN_BIT_AND:
            case TOKEN_BIT_OR:
            case TOKEN_CARROT: {
                type = { .type = AST_VARIABLE_NUMBER, .count = 1 };
            } break;
            default: {
                assert(false);
            } break;
        }
    }


    return type;

}

AstRecord *ast_addNewRecord(CompilerState *state, char *name) {
    AstRecord record = AstRecord::init(name);
    AstRecord *result = state->records.insert(name, record);
    // printf("Record added %s\n", name);
    return result;
}

TypeCheckerType typeCheckExpression(CompilerState *state, AstExpression *expression, u64 flags) {
    TypeCheckerType result = {};
    switch(expression->type) {
        case AST_EXPRESSION_TYPE_STRUCT_DECLARATION: {
            if(state->record) {
                state->parser.logError("Cannot define a struct inside another struct.");
            }
            //NOTE: Give context that we're in a struct block
            state->record = ast_addNewRecord(state, expression->name);

            typeCheckBlockExpression(state, expression);

            //NOTE: Remove the context that we were in a block
            state->record = 0;

        } break;
        case AST_EXPRESSION_TYPE_BLOCK: {
            typeCheckBlockExpression(state, expression);
        } break;
        case AST_EXPRESSION_TYPE_ASSIGN: {
            result = typeCheckAssignExpression(state, expression);
        } break;
        case AST_EXPRESSION_TYPE_LITERAL: {
            result = typeCheckLiteralExpression(state, expression);
        } break;
        case AST_EXPRESSION_TYPE_NAMED: {
            char *name = nullTerminateArena(expression->token.at, expression->token.size, &globalPerFrameArena);

            if(flags & TYPE_CHECK_MEMBER_ACCESS) {
                //NOTE: Assume it's a member access member, so don't check for a variable becuase it's a child of the original member name which is handled in the function that calls this one.
                result.type = AST_VARIABLE_RECORD;
                result.name = name;
            } else {
                if(state->flags & TYPE_CHECK_WRITE) {
                    //NOTE: Don't check if variable exists yet
                    result.name = name;
                } else {
                    AstVariable *variable = getCompilerVariable(state, name);

                    if(!variable) {
                        state->parser.error = "Variable not declared";
                    } else {
                        result = variable->type;
                        result.name = name;
                    }
                }
            }
        } break;
        case AST_EXPRESSION_TYPE_MEMBER_ACCESS: {
            result = typeCheckMemberAccessExpression(state, expression);
        } break;
        case AST_EXPRESSION_TYPE_OPERATOR: {
            result = typeCheckOperatorExpression(state, expression);
        } break;
        case AST_EXPRESSION_TYPE_PREFIX: {
            result = typeCheckPrefixExpression(state, expression);
        } break;
        case AST_EXPRESSION_TYPE_POSTFIX: {
             result = typeCheckPostfixExpression(state, expression);
        } break;
        case AST_EXPRESSION_TYPE_CALL: {
            result = typeCheckCallExpression(state, expression);
        } break;
        case AST_EXPRESSION_TYPE_ARRAY_ACCESS: {
            result = typeCheckArrayAccessExpression(state, expression);
        } break;
        default: {
            assert(false);
        } break;
    }
    return result;
}