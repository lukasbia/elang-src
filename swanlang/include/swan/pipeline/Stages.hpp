#pragma once
#include "swan/pipeline/Stage.hpp"
#include "swan/frontend/SourceManager.hpp"
#include "swan/frontend/ModuleResolver.hpp"
#include "swan/ir/IR.hpp"
#include "swan/hir/HIR.hpp"
#include "swan/thir/THIR.hpp"
#include "swan/sil/SIL.hpp"
#include "swan/mir/MIR.hpp"
#include "swan/cmm/CMM.hpp"
#include "swan/linker/Linker.hpp"

namespace swan::monomorphization {
class Collector { public: static pipeline::StageResult run(const ir::Module& module); };
class Specializer { public: static pipeline::StageResult run(ir::Module& module); };
}
namespace swan::llvm_backend {
struct LLVMModuleResult;
struct LLVMObjectResult;
class Generator {
public:
    static pipeline::StageResult run();
    static pipeline::StageResult run(const ir::Module& source, LLVMModuleResult& output);
};
class Verifier {
public:
    static pipeline::StageResult run();
    static pipeline::StageResult run(const LLVMModuleResult& module);
};
class Optimizer {
public:
    static pipeline::StageResult run();
    static pipeline::StageResult run(LLVMModuleResult& module, unsigned optimizationLevel = 2);
};
class TargetCodeGenerator {
public:
    static pipeline::StageResult run();
    static pipeline::StageResult run(
        LLVMModuleResult& module,
        LLVMObjectResult& output,
        const std::string& targetTriple = {},
        const std::string& cpu = "generic"
    );
};
}
namespace swan::emitter {
class Emitter {
public:
    static pipeline::StageResult run();
    static pipeline::StageResult run(const llvm_backend::LLVMObjectResult& object,
                                     const std::string& outputPath);
    static pipeline::StageResult run(const llvm_backend::LLVMModuleResult& module,
                                     const std::string& outputPath);
};
}
