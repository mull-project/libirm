//
//  Copyright 2019 Mull Project
//
//  Licensed under the Apache License, Version 2.0 (the "License");
//  you may not use this file except in compliance with the License.
//  You may obtain a copy of the License at
//
//    http://www.apache.org/licenses/LICENSE-2.0
//
//  Unless required by applicable law or agreed to in writing, software
//  distributed under the License is distributed on an "AS IS" BASIS,
//  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
//  See the License for the specific language governing permissions and
//  limitations under the License.
//

#include "irm/EraseCall.h"
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/Instructions.h>

llvm::CallBase *irm::getCallOrInvoke(llvm::Instruction *instruction) {
  /// `callbr` is also a CallBase, but it has several normal destinations
  if (llvm::isa<llvm::CallInst>(instruction) || llvm::isa<llvm::InvokeInst>(instruction)) {
    return llvm::cast<llvm::CallBase>(instruction);
  }
  return nullptr;
}

void irm::eraseCall(llvm::CallBase *call) {
  if (auto *invoke = llvm::dyn_cast<llvm::InvokeInst>(call)) {
    llvm::IRBuilder<>(invoke).CreateBr(invoke->getNormalDest());
    invoke->getUnwindDest()->removePredecessor(invoke->getParent());
  }
  call->eraseFromParent();
}
