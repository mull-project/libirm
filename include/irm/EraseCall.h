#pragma once

#include <llvm/IR/InstrTypes.h>

namespace irm {

/// Returns the instruction as a `call` or `invoke`, nullptr for anything else
llvm::CallBase *getCallOrInvoke(llvm::Instruction *instruction);

/// Erases the call; an `invoke` is replaced with a branch to its normal destination
void eraseCall(llvm::CallBase *call);

} // namespace irm
