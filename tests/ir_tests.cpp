#include "swan/lexer.hpp"
#include "swan/ir/ir.hpp"
#include "swan/parser/parser.hpp"
#include "swan/semantic/semantic_analyzer.hpp"

#include <cassert>
#include <string>
#include <utility>

struct FrontendResult {
    swan::ast::Program program;
    swan::semantic::AnalysisResult semantic;
};

static FrontendResult buildFrontend(const std::string& source) {
    swan::Lexer lexer(source, "ir-test.bac");
    auto lexed = lexer.tokenize();

    assert(lexed.ok());

    swan::parser::Parser parser(std::move(lexed.tokens));
    auto parsed = parser.parse();

    assert(parsed.ok());

    swan::semantic::SemanticAnalyzer analyzer;
    auto semantic = analyzer.analyze(parsed);

    return {
        std::move(parsed.program),
        std::move(semantic)
    };
}

int main() {
    auto program = buildFrontend(
        "fn add(a int, b int) -> int\n"
        "    let total = a + b\n"
        "    return total\n"
        "let answer = add(20, 22)\n"
        "if true\n"
        "    print(\"ready\")\n"
        "else\n"
        "    print(\"unavailable\")\n"
    );

    assert(program.semantic.ok());

    swan::ir::IRGenerator generator;
    auto generated = generator.generate(program.program, program.semantic);

    assert(generated.ok());
    assert(generated.module.functions.size() == 2);
    assert(generated.module.functions.front().name == "add");
    assert(generated.module.functions.front().symbol != swan::ir::InvalidSymbol);
    assert(generated.module.functions.front().parameters.size() == 2);
    assert(!generated.module.symbols.empty());

    auto loopProgram = buildFrontend(
        "var sum int = 0\n"
        "for i in 1 upto 3\n"
        "    sum = sum + i\n"
        "while sum < 10\n"
        "    sum = sum + 1\n"
        "loop\n"
        "    break\n"
    );

    assert(loopProgram.semantic.ok());

    auto loopIR = generator.generate(loopProgram.program, loopProgram.semantic);

    assert(loopIR.ok());
    assert(loopIR.module.functions.size() == 1);
    assert(loopIR.module.functions.front().blocks.size() >= 8);

    auto arrayAndIteratorProgram = buildFrontend(
        "var total int = 0\n"
        "let values = [1, 2, 3]\n"
        "values[1] = 5\n"
        "for item in values\n"
        "    total = total + item\n"
        "let first = values[0]\n"
        "let count = values.length\n"
    );

    assert(arrayAndIteratorProgram.semantic.ok());
    auto arrayAndIteratorIR = generator.generate(
        arrayAndIteratorProgram.program,
        arrayAndIteratorProgram.semantic
    );
    assert(arrayAndIteratorIR.ok());

    bool sawArrayConstruction = false;
    bool sawIndexedRead = false;
    bool sawIndexedWrite = false;
    bool sawIteratorBegin = false;
    bool sawIteratorHasNext = false;
    bool sawIteratorNext = false;
    for (const auto& function : arrayAndIteratorIR.module.functions) {
        for (const auto& block : function.blocks) {
            for (const auto& instruction : block.instructions) {
                sawArrayConstruction |= instruction.opcode ==
                    swan::ir::Opcode::ArrayConstruct;
                sawIndexedRead |= instruction.opcode ==
                    swan::ir::Opcode::GetIndex;
                sawIndexedWrite |= instruction.opcode ==
                    swan::ir::Opcode::SetIndex;
                sawIteratorBegin |= instruction.opcode ==
                    swan::ir::Opcode::IteratorBegin;
                sawIteratorHasNext |= instruction.opcode ==
                    swan::ir::Opcode::IteratorHasNext;
                sawIteratorNext |= instruction.opcode ==
                    swan::ir::Opcode::IteratorNext;
            }
        }
    }
    assert(sawArrayConstruction);
    assert(sawIndexedRead);
    assert(sawIndexedWrite);
    assert(sawIteratorBegin);
    assert(sawIteratorHasNext);
    assert(sawIteratorNext);

    auto dynamicFunctionProgram = buildFrontend(
        "fn apply(callback Function<int,int>, value int) -> int\n"
        "    return callback(value)\n"
        "fn increment(value int) -> int\n"
        "    return value + 1\n"
        "fn main() -> int\n"
        "    return apply(increment, 41)\n"
    );
    assert(dynamicFunctionProgram.semantic.ok());
    auto dynamicFunctionIR = generator.generate(
        dynamicFunctionProgram.program,
        dynamicFunctionProgram.semantic
    );
    assert(dynamicFunctionIR.ok());
    bool sawDynamicIndirectCall = false;
    for (const auto& function : dynamicFunctionIR.module.functions) {
        if (function.name != "apply") continue;
        for (const auto& block : function.blocks) {
            for (const auto& instruction : block.instructions) {
                sawDynamicIndirectCall |= instruction.opcode ==
                    swan::ir::Opcode::IndirectCall;
            }
        }
    }
    assert(sawDynamicIndirectCall);

    auto asyncAwaitProgram = buildFrontend(
        "async fn compute(value int) -> int\n"
        "    return value + 1\n"
        "async fn caller() -> int\n"
        "    return await compute(41)\n"
    );
    assert(asyncAwaitProgram.semantic.ok());
    auto asyncAwaitIR = generator.generate(
        asyncAwaitProgram.program,
        asyncAwaitProgram.semantic
    );
    assert(asyncAwaitIR.ok());
    bool sawTaskConstruction = false;
    bool sawTaskExtraction = false;
    bool sawAsyncFunctionType = false;
    for (const auto& function : asyncAwaitIR.module.functions) {
        sawAsyncFunctionType |= function.name == "compute" &&
            function.returnType.kind == swan::ir::TypeKind::Task;
        for (const auto& block : function.blocks) {
            for (const auto& instruction : block.instructions) {
                sawTaskConstruction |= instruction.opcode ==
                    swan::ir::Opcode::TaskConstruct;
                sawTaskExtraction |= instruction.opcode ==
                    swan::ir::Opcode::TaskGet;
            }
        }
    }
    assert(sawAsyncFunctionType);
    assert(sawTaskConstruction);
    assert(sawTaskExtraction);

    auto nestedClosureProgram = buildFrontend(
        "fn outer(value int) -> int\n"
        "    var offset int = 5\n"
        "    fn inner() -> int\n"
        "        return value + offset\n"
        "    let callback = inner\n"
        "    return callback()\n"
    );
    assert(nestedClosureProgram.semantic.ok());
    auto nestedClosureIR = generator.generate(
        nestedClosureProgram.program,
        nestedClosureProgram.semantic
    );
    assert(nestedClosureIR.ok());
    bool sawClosureReference = false;
    bool sawClosureIndirectCall = false;
    bool sawCapturedLoad = false;
    bool sawNestedCaptures = false;
    for (const auto& function : nestedClosureIR.module.functions) {
        if (function.name == "inner" || function.name == "outer.inner") {
            sawNestedCaptures = function.captures.size() == 2;
        }
        for (const auto& block : function.blocks) {
            for (const auto& instruction : block.instructions) {
                sawClosureReference |= instruction.opcode ==
                    swan::ir::Opcode::FunctionReference;
                sawClosureIndirectCall |= instruction.opcode ==
                    swan::ir::Opcode::IndirectCall;
                sawCapturedLoad |= instruction.opcode == swan::ir::Opcode::Load &&
                    instruction.symbol != swan::ir::InvalidSymbol;
            }
        }
    }
    assert(sawNestedCaptures);
    assert(sawClosureReference);
    assert(sawClosureIndirectCall);
    assert(sawCapturedLoad);

    auto payloadEnumProgram = buildFrontend(
        "enum Result\n"
        "    Ok(value int)\n"
        "    Failed\n"
        "let success = Result.Ok(42)\n"
        "let failed = Result.Failed\n"
        "match success\n"
        "    case Result.Ok\n"
        "        pass\n"
        "    case Result.Failed\n"
        "        pass\n"
    );
    assert(payloadEnumProgram.semantic.ok());
    auto payloadEnumIR = generator.generate(
        payloadEnumProgram.program,
        payloadEnumProgram.semantic
    );
    assert(payloadEnumIR.ok());
    assert(payloadEnumIR.module.types.size() == 1);
    assert(payloadEnumIR.module.types.front().kind == "enum");
    assert(payloadEnumIR.module.types.front().members.front().payloadNames.size() == 1);
    bool sawPayloadConstruction = false;
    for (const auto& function : payloadEnumIR.module.functions) {
        for (const auto& block : function.blocks) {
            for (const auto& instruction : block.instructions) {
                sawPayloadConstruction |= instruction.opcode ==
                    swan::ir::Opcode::EnumConstruct;
            }
        }
    }
    assert(sawPayloadConstruction);

    auto aggregateProgram = buildFrontend(
        "struct User\n"
        "    id int\n"
        "enum State\n"
        "    Ready\n"
        "type UserId = int\n"
    );

    assert(aggregateProgram.semantic.ok());

    auto aggregateIR = generator.generate(
        aggregateProgram.program,
        aggregateProgram.semantic
    );

    assert(aggregateIR.ok());
    assert(aggregateIR.module.types.size() == 2);
    assert(aggregateIR.module.types.front().members.size() == 1);

    auto enumAndStringProgram = buildFrontend(
        "enum Direction\n"
        "    North\n"
        "    South\n"
        "fn direction() -> Direction\n"
        "    return Direction.South\n"
        "fn greeting() -> string\n"
        "    return \"Swan\" + \"Lang\"\n"
        "let initialDirection = Direction.North\n"
    );

    assert(enumAndStringProgram.semantic.ok());

    auto enumAndStringIR = generator.generate(
        enumAndStringProgram.program,
        enumAndStringProgram.semantic
    );

    assert(enumAndStringIR.ok());

    bool sawEnumVariant = false;
    bool sawStringConcatenation = false;

    for (const auto& function : enumAndStringIR.module.functions) {
        for (const auto& block : function.blocks) {
            for (const auto& instruction : block.instructions) {
                if (instruction.opcode == swan::ir::Opcode::Constant &&
                    instruction.type.kind == swan::ir::TypeKind::Enum &&
                    instruction.text == "1") {
                    sawEnumVariant = true;
                }

                if (instruction.opcode == swan::ir::Opcode::Binary &&
                    instruction.text == "+" &&
                    instruction.type.kind == swan::ir::TypeKind::String) {
                    sawStringConcatenation = true;
                }
            }
        }
    }

    assert(sawEnumVariant);
    assert(sawStringConcatenation);

    auto invalidProgram = buildFrontend(
        "let value = missing\n"
    );

    assert(!invalidProgram.semantic.ok());

    auto rejectedIR = generator.generate(
        invalidProgram.program,
        invalidProgram.semantic
    );

    assert(!rejectedIR.ok());
    assert(rejectedIR.module.functions.empty());

    auto verifierProgram = buildFrontend(
        "let value = 10\n"
    );

    auto verifierIR = generator.generate(
        verifierProgram.program,
        verifierProgram.semantic
    );

    assert(verifierIR.ok());

    swan::ir::Verifier verifier;
    const auto verifierDiagnostics = verifier.verify(verifierIR.module);

    assert(verifierDiagnostics.empty());

    swan::ir::Module malformedModule;
    swan::ir::Function malformedFunction;
    malformedFunction.name = "malformed";
    swan::ir::BasicBlock malformedBlock;
    malformedBlock.id = 1;
    malformedBlock.name = "entry";

    swan::ir::Instruction malformedLoad;
    malformedLoad.opcode = swan::ir::Opcode::Load;
    malformedLoad.result = 1;
    malformedLoad.operands = {999};
    malformedBlock.instructions.push_back(malformedLoad);

    swan::ir::Terminator malformedReturn;
    malformedReturn.kind = swan::ir::Terminator::Kind::Return;
    malformedReturn.value = 999;
    malformedBlock.terminator = malformedReturn;
    malformedFunction.blocks.push_back(malformedBlock);
    malformedModule.functions.push_back(malformedFunction);

    const auto malformedDiagnostics = verifier.verify(malformedModule);
    assert(malformedDiagnostics.size() >= 2);

    swan::ir::Module unterminatedModule;
    swan::ir::Function unterminatedFunction;
    unterminatedFunction.name = "unterminated";
    swan::ir::BasicBlock unterminatedBlock;
    unterminatedBlock.id = 1;
    unterminatedBlock.name = "entry";
    unterminatedFunction.blocks.push_back(unterminatedBlock);
    unterminatedModule.functions.push_back(unterminatedFunction);

    const auto unterminatedDiagnostics = verifier.verify(unterminatedModule);
    assert(!unterminatedDiagnostics.empty());

    swan::ir::Module duplicateSymbolModule;
    swan::ir::Function firstFunction;
    firstFunction.name = "first";
    firstFunction.symbol = 42;
    swan::ir::BasicBlock firstEntry;
    firstEntry.id = 1;
    firstEntry.name = "entry";
    firstEntry.terminator.kind = swan::ir::Terminator::Kind::Return;
    firstFunction.blocks.push_back(firstEntry);

    swan::ir::Function secondFunction;
    secondFunction.name = "second";
    secondFunction.symbol = 42;
    swan::ir::BasicBlock secondEntry;
    secondEntry.id = 1;
    secondEntry.name = "entry";
    secondEntry.terminator.kind = swan::ir::Terminator::Kind::Return;
    secondFunction.blocks.push_back(secondEntry);

    duplicateSymbolModule.functions.push_back(firstFunction);
    duplicateSymbolModule.functions.push_back(secondFunction);

    const auto duplicateSymbolDiagnostics = verifier.verify(duplicateSymbolModule);
    assert(!duplicateSymbolDiagnostics.empty());

    swan::ir::Module useBeforeDefinitionModule;
    swan::ir::Function useBeforeDefinitionFunction;
    useBeforeDefinitionFunction.name = "use_before_definition";
    swan::ir::BasicBlock useBeforeDefinitionBlock;
    useBeforeDefinitionBlock.id = 1;
    useBeforeDefinitionBlock.name = "entry";

    swan::ir::Instruction earlyUse;
    earlyUse.opcode = swan::ir::Opcode::Unary;
    earlyUse.result = 1;
    earlyUse.operands = {2};
    earlyUse.text = "-";
    useBeforeDefinitionBlock.instructions.push_back(earlyUse);

    swan::ir::Instruction lateDefinition;
    lateDefinition.opcode = swan::ir::Opcode::Constant;
    lateDefinition.result = 2;
    lateDefinition.type = {swan::ir::TypeKind::Int, "i64"};
    lateDefinition.text = "1";
    useBeforeDefinitionBlock.instructions.push_back(lateDefinition);

    swan::ir::Terminator useBeforeDefinitionReturn;
    useBeforeDefinitionReturn.kind = swan::ir::Terminator::Kind::Return;
    useBeforeDefinitionBlock.terminator = useBeforeDefinitionReturn;
    useBeforeDefinitionFunction.blocks.push_back(useBeforeDefinitionBlock);
    useBeforeDefinitionModule.functions.push_back(useBeforeDefinitionFunction);

    const auto useBeforeDefinitionDiagnostics =
        verifier.verify(useBeforeDefinitionModule);
    assert(!useBeforeDefinitionDiagnostics.empty());

    swan::ir::Module nonDominatingDefinitionModule;
    swan::ir::Function nonDominatingDefinitionFunction;
    nonDominatingDefinitionFunction.name = "non_dominating_definition";

    swan::ir::BasicBlock dominanceEntry;
    dominanceEntry.id = 1;
    dominanceEntry.name = "entry";

    swan::ir::Instruction branchCondition;
    branchCondition.opcode = swan::ir::Opcode::Constant;
    branchCondition.result = 1;
    branchCondition.type = {swan::ir::TypeKind::Bool, "bool"};
    branchCondition.text = "true";
    dominanceEntry.instructions.push_back(branchCondition);

    swan::ir::Terminator split;
    split.kind = swan::ir::Terminator::Kind::ConditionalBranch;
    split.condition = 1;
    split.first = 2;
    split.second = 3;
    dominanceEntry.terminator = split;

    swan::ir::BasicBlock definingBranch;
    definingBranch.id = 2;
    definingBranch.name = "defining";
    swan::ir::Instruction branchLocalValue;
    branchLocalValue.opcode = swan::ir::Opcode::Constant;
    branchLocalValue.result = 2;
    branchLocalValue.type = {swan::ir::TypeKind::Int, "i64"};
    branchLocalValue.text = "42";
    definingBranch.instructions.push_back(branchLocalValue);
    swan::ir::Terminator definingReturn;
    definingReturn.kind = swan::ir::Terminator::Kind::Return;
    definingBranch.terminator = definingReturn;

    swan::ir::BasicBlock usingBranch;
    usingBranch.id = 3;
    usingBranch.name = "using";
    swan::ir::Instruction invalidCrossBlockUse;
    invalidCrossBlockUse.opcode = swan::ir::Opcode::Unary;
    invalidCrossBlockUse.result = 3;
    invalidCrossBlockUse.operands = {2};
    invalidCrossBlockUse.text = "-";
    usingBranch.instructions.push_back(invalidCrossBlockUse);
    swan::ir::Terminator usingReturn;
    usingReturn.kind = swan::ir::Terminator::Kind::Return;
    usingBranch.terminator = usingReturn;

    nonDominatingDefinitionFunction.blocks.push_back(dominanceEntry);
    nonDominatingDefinitionFunction.blocks.push_back(definingBranch);
    nonDominatingDefinitionFunction.blocks.push_back(usingBranch);
    nonDominatingDefinitionModule.functions.push_back(
        nonDominatingDefinitionFunction
    );

    const auto nonDominatingDiagnostics =
        verifier.verify(nonDominatingDefinitionModule);
    assert(!nonDominatingDiagnostics.empty());

    swan::ir::Module invalidExternalModule;
    swan::ir::Function invalidExternalFunction;
    invalidExternalFunction.name = "external_duplicate_parameters";
    invalidExternalFunction.external = true;

    swan::ir::Parameter firstExternalParameter;
    firstExternalParameter.value = 1;
    firstExternalParameter.symbol = 100;
    firstExternalParameter.name = "first";

    swan::ir::Parameter secondExternalParameter;
    secondExternalParameter.value = 1;
    secondExternalParameter.symbol = 101;
    secondExternalParameter.name = "second";

    invalidExternalFunction.parameters.push_back(firstExternalParameter);
    invalidExternalFunction.parameters.push_back(secondExternalParameter);
    invalidExternalModule.functions.push_back(invalidExternalFunction);

    const auto invalidExternalDiagnostics =
        verifier.verify(invalidExternalModule);
    assert(!invalidExternalDiagnostics.empty());

    swan::ir::Module invalidInstructionModule;
    swan::ir::Function invalidInstructionFunction;
    invalidInstructionFunction.name = "invalid_instruction_result";

    swan::ir::BasicBlock invalidInstructionEntry;
    invalidInstructionEntry.id = 1;
    invalidInstructionEntry.name = "entry";

    swan::ir::Instruction invalidStore;
    invalidStore.opcode = swan::ir::Opcode::Store;
    invalidStore.result = 1;
    invalidStore.operands = {2, 3};
    invalidStore.type = {swan::ir::TypeKind::Void, "void"};
    invalidInstructionEntry.instructions.push_back(invalidStore);

    swan::ir::Terminator invalidInstructionReturn;
    invalidInstructionReturn.kind = swan::ir::Terminator::Kind::Return;
    invalidInstructionEntry.terminator = invalidInstructionReturn;
    invalidInstructionFunction.blocks.push_back(invalidInstructionEntry);
    invalidInstructionModule.functions.push_back(invalidInstructionFunction);

    const auto invalidInstructionDiagnostics =
        verifier.verify(invalidInstructionModule);
    assert(!invalidInstructionDiagnostics.empty());

    swan::ir::Module malformedTerminatorModule;
    swan::ir::Function malformedTerminatorFunction;
    malformedTerminatorFunction.name = "malformed_terminator";

    swan::ir::BasicBlock malformedTerminatorEntry;
    malformedTerminatorEntry.id = 1;
    malformedTerminatorEntry.name = "entry";

    swan::ir::Terminator malformedBranch;
    malformedBranch.kind = swan::ir::Terminator::Kind::Branch;
    malformedBranch.first = 2;
    malformedBranch.second = 3;
    malformedTerminatorEntry.terminator = malformedBranch;

    swan::ir::BasicBlock malformedTerminatorTarget;
    malformedTerminatorTarget.id = 2;
    malformedTerminatorTarget.name = "target";
    malformedTerminatorTarget.terminator.kind =
        swan::ir::Terminator::Kind::Return;

    malformedTerminatorFunction.blocks.push_back(malformedTerminatorEntry);
    malformedTerminatorFunction.blocks.push_back(malformedTerminatorTarget);
    malformedTerminatorModule.functions.push_back(malformedTerminatorFunction);

    const auto malformedTerminatorDiagnostics =
        verifier.verify(malformedTerminatorModule);
    assert(!malformedTerminatorDiagnostics.empty());

    auto compoundAssignmentProgram = buildFrontend(
        "fn main() -> int\n"
        "    var count int = 0\n"
        "    count += 1\n"
        "    count -= 2\n"
        "    return count\n"
    );
    assert(compoundAssignmentProgram.semantic.ok());
    auto compoundAssignmentIR = generator.generate(
        compoundAssignmentProgram.program,
        compoundAssignmentProgram.semantic
    );
    assert(compoundAssignmentIR.ok());
    bool sawCompoundAdd = false;
    bool sawCompoundSubtract = false;
    for (const auto& function : compoundAssignmentIR.module.functions) {
        for (const auto& block : function.blocks) {
            for (const auto& instruction : block.instructions) {
                if (instruction.opcode != swan::ir::Opcode::Binary) continue;
                sawCompoundAdd |= instruction.text == "+";
                sawCompoundSubtract |= instruction.text == "-";
            }
        }
    }
    assert(sawCompoundAdd);
    assert(sawCompoundSubtract);

    return 0;
}
