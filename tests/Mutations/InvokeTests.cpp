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

#include <gtest/gtest.h>
#include <irm/irm.h>
#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Verifier.h>

using namespace irm;

/// Two invokes sharing a landing pad, which has a phi with a value for each of them:
///   entry:  %result = invoke T @callee() to label %normal unwind label %unwind
///   normal: invoke void @other() to label %exit unwind label %unwind
struct InvokeTest : public ::testing::Test {
  llvm::LLVMContext context;
  llvm::Module module{ "test", context };
  llvm::BasicBlock *entry = nullptr;
  llvm::BasicBlock *normal = nullptr;
  llvm::BasicBlock *unwind = nullptr;
  llvm::BasicBlock *exit = nullptr;
  llvm::InvokeInst *invoke = nullptr;
  llvm::InvokeInst *other = nullptr;
  llvm::PHINode *phi = nullptr;
  llvm::ReturnInst *ret = nullptr;

  void build(llvm::Type *type) {
    auto intType = llvm::Type::getInt32Ty(context);
    auto voidType = llvm::Type::getVoidTy(context);
    auto linkage = llvm::Function::ExternalLinkage;
    auto calleeType = llvm::FunctionType::get(type, false);
    auto callee = llvm::Function::Create(calleeType, linkage, "callee", module);
    auto otherCallee =
        llvm::Function::Create(llvm::FunctionType::get(voidType, false), linkage, "other", module);
    auto personality = llvm::Function::Create(
        llvm::FunctionType::get(intType, true), linkage, "__gxx_personality_v0", module);
    auto function = llvm::Function::Create(calleeType, linkage, "test", module);
    function->setPersonalityFn(personality);

    entry = llvm::BasicBlock::Create(context, "entry", function);
    normal = llvm::BasicBlock::Create(context, "normal", function);
    unwind = llvm::BasicBlock::Create(context, "unwind", function);
    exit = llvm::BasicBlock::Create(context, "exit", function);

    llvm::IRBuilder<> builder(entry);
    invoke = builder.CreateInvoke(callee, normal, unwind);
    builder.SetInsertPoint(normal);
    other = builder.CreateInvoke(otherCallee, exit, unwind);
    builder.SetInsertPoint(exit);
    ret = type->isVoidTy() ? builder.CreateRetVoid() : builder.CreateRet(invoke);

    builder.SetInsertPoint(unwind);
    phi = builder.CreatePHI(intType, 2);
    phi->addIncoming(builder.getInt32(1), entry);
    phi->addIncoming(builder.getInt32(2), normal);
    auto pointerType = llvm::PointerType::get(context, 0);
    auto padType = llvm::StructType::get(context, { pointerType, intType });
    auto pad = builder.CreateLandingPad(padType, 0);
    pad->setCleanup(true);
    builder.CreateResume(pad);
  }

  bool isValid() {
    return !llvm::verifyModule(module, &llvm::errs());
  }
};

TEST_F(InvokeTest, removeVoidCall) {
  build(llvm::Type::getVoidTy(context));
  ASSERT_TRUE(isValid());

  RemoveVoidFunctionCall mutator;
  ASSERT_TRUE(mutator.canMutate(invoke));
  ASSERT_FALSE(RemoveVoidIntrinsicsCall().canMutate(invoke));
  ASSERT_FALSE(IntCallReplacement(0).canMutate(invoke));

  mutator.mutate(invoke);
  ASSERT_TRUE(isValid());
  ASSERT_EQ(entry->size(), 1U);
  ASSERT_EQ(entry->getSingleSuccessor(), normal);
  ASSERT_EQ(unwind->getSinglePredecessor(), normal);
}

TEST_F(InvokeTest, removeLastInvokeOfLandingPad) {
  build(llvm::Type::getVoidTy(context));

  RemoveVoidFunctionCall mutator;
  mutator.mutate(invoke);
  mutator.mutate(other);
  ASSERT_TRUE(isValid());
  ASSERT_EQ(normal->getSingleSuccessor(), exit);
  ASSERT_TRUE(llvm::pred_empty(unwind));
}

TEST_F(InvokeTest, replaceCall) {
  build(llvm::Type::getInt32Ty(context));
  ASSERT_TRUE(isValid());

  IntCallReplacement mutator(15);
  ASSERT_TRUE(mutator.canMutate(invoke));
  ASSERT_FALSE(RemoveVoidFunctionCall().canMutate(invoke));
  ASSERT_FALSE(FloatCallReplacement(15).canMutate(invoke));
  ASSERT_EQ(mutator.describeReplacement(invoke), "15");

  mutator.mutate(invoke);
  ASSERT_TRUE(isValid());
  ASSERT_EQ(entry->getSingleSuccessor(), normal);
  auto constant = llvm::dyn_cast<llvm::ConstantInt>(ret->getReturnValue());
  ASSERT_NE(constant, nullptr);
  ASSERT_EQ(constant->getZExtValue(), 15U);
}

TEST_F(InvokeTest, noreturn) {
  build(llvm::Type::getVoidTy(context));
  RemoveVoidFunctionCall mutator;
  ASSERT_TRUE(mutator.canMutate(other));
  other->setDoesNotReturn();
  ASSERT_FALSE(mutator.canMutate(other));
  invoke->getCalledFunction()->setDoesNotReturn();
  ASSERT_FALSE(mutator.canMutate(invoke));
}
