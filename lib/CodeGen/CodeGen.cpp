#include "llracket/CodeGen/CodeGen.h"
#include "llvm/ADT/StringMap.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/LLVMContext.h"
#include "llvm/IR/Module.h"
#include "llvm/Support/raw_ostream.h"
#include <vector>

using namespace llvm;

namespace {
class ToIRVisitor : public ASTVisitorCRTP<ToIRVisitor, void> {
  Module *M;
  IRBuilder<> Builder;
  Type *VoidTy;
  Type *Int64Ty;
  Type *Int32Ty;
  Type *Int1Ty;
  PointerType *PtrTy;
  Constant *Int32Zero;
  Value *V;
  // StringMap<Value *> nameMap;
  std::vector<std::tuple<StringRef, Value*, Type*>> nameMap;
  std::uint64_t numif = 0;
  std::uint64_t numvar = 0;
  std::uint64_t numwhile = 0;
  std::uint64_t numvec = 0;

public:
  virtual ~ToIRVisitor() {}
  using enum NodeType::TypeFlags;

  ToIRVisitor(Module *M) : M(M), Builder(M->getContext()) {
    VoidTy = Type::getVoidTy(M->getContext());
    Int64Ty = Type::getInt64Ty(M->getContext());
    Int32Ty = Type::getInt32Ty(M->getContext());
    Int1Ty = Type::getInt1Ty(M->getContext());
    PtrTy = PointerType::getUnqual(M->getContext());
    Int32Zero = ConstantInt::get(Int32Ty, 0, true);
  }

  void visitNode(AST *node) {
    if (auto n = llvm::dyn_cast<Program>(node)) { n->accept(*this); }

    if (auto n = llvm::dyn_cast<LiteralInt>(node)) { n->accept(*this); }
    if (auto n = llvm::dyn_cast<LiteralBool>(node)) { n->accept(*this); }
    if (auto n = llvm::dyn_cast<LiteralVoid>(node)) { n->accept(*this); }
    if (auto n = llvm::dyn_cast<LiteralVector>(node)) { n->accept(*this); }
    
    if (auto n = llvm::dyn_cast<PrimNullaryRead>(node)) { n->accept(*this); }

    if (auto n = llvm::dyn_cast<PrimUnaryMinus>(node)) { n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimUnaryLogNot>(node)) { n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimUnaryVarRef>(node)) { n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimUnaryVecLen>(node)) { n->accept(*this); }
    
    if (auto n = llvm::dyn_cast<PrimBinaryLet>(node)) { n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimBinarySet>(node)) { n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimBinaryPlus>(node)) { n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimBinaryCmpLT>(node)) { n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimBinaryCmpGT>(node)) { n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimBinaryBegin>(node)) { n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimBinaryEqual>(node)) { n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimBinaryLogOr>(node)) { n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimBinaryMinus>(node)) { n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimBinaryWhile>(node)) { n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimBinaryCmpLTE>(node)) { n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimBinaryCmpGTE>(node)) { n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimBinaryLogAnd>(node)) { n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimBinaryVarDef>(node)) { n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimBinaryVecRef>(node)) { n->accept(*this); }
    
    if (auto n = llvm::dyn_cast<PrimTernaryVecSet>(node)) { n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimTernaryIf>(node)) { n->accept(*this); }
  }

  void run(AST *Tree) {
    FunctionType *MainFty = FunctionType::get(Int32Ty, {Int32Ty, PtrTy}, false);
    Function *MainFn =
        Function::Create(MainFty, GlobalValue::ExternalLinkage, "main", M);
    BasicBlock *BB = BasicBlock::Create(M->getContext(), "entry", MainFn);
    Builder.SetInsertPoint(BB);
    visitNode(Tree);
    if (!Tree->typeInfo->isType(TypeVoid)) {
      FunctionType *WriteFnTy = FunctionType::get(VoidTy, {V->getType()}, false);
      Function *WriteFn = Function::Create(
          WriteFnTy, GlobalValue::ExternalLinkage, Tree->typeInfo->isType(TypeInt) ? "write_int" : "write_bool", M);
      Builder.CreateCall(WriteFnTy, WriteFn, {V});
    }
    Builder.CreateRet(Int32Zero);
  }

  virtual void visit(Program &node) { visitNode(node.getExpr()); }

  virtual void visit(PrimNullaryRead &node) {
    Function *ReadFn;
    if ((ReadFn = M->getFunction("read_value")) == nullptr) {
      FunctionType *ReadFty = FunctionType::get(node.typeInfo->isType(TypeInt) ? Int32Ty : Int1Ty, {Int32Ty}, false);
      ReadFn = Function::Create(ReadFty, GlobalValue::ExternalLinkage,
                                "read_value", M);
    }
    V = Builder.CreateCall(ReadFn, {ConstantInt::get(Int32Ty, node.typeInfo->isType(TypeInt) ? 0 : 1, true)});
  }

  virtual void visit(PrimUnaryMinus &node) {
    visitNode(node.getParam<0>());
    V = Builder.CreateNSWNeg(V);
  }
  virtual void visit(PrimUnaryLogNot &node) {
    visitNode(node.getParam<0>());
    V = Builder.CreateNot(V);
  }
  virtual void visit(PrimUnaryVarRef &node) {
    auto name = node.getParam<0>();
    for (auto it = nameMap.rbegin(); it != nameMap.rend(); it++) {
      std::tuple<StringRef, Value*, Type*>& tup = *it;
      if (std::get<StringRef>(tup) == name) {
        V = Builder.CreateLoad(std::get<Type*>(tup), std::get<Value*>(tup));
        return;
      }
    }
  }
  virtual void visit(PrimUnaryVecLen &node) {
    visitNode(node.getParam<0>());
    V = ConstantInt::get(Int32Ty, llvm::cast<ArrayType>(llvm::cast<AllocaInst>(V)->getAllocatedType())->getNumElements());
  }

  virtual void visit(PrimBinaryVarDef &node) {
    auto name = node.getParam<0>();
    auto data = node.getParam<1>();
    
    visitNode(data);
    Value *varVal = V;
    Type *varType = V->getType();      
    
    auto ptr = Builder.CreateAlloca(varType, nullptr, "var"+std::to_string(numvar++));
    Builder.CreateStore(varVal, ptr);
    nameMap.emplace_back(name, ptr, varType);
  }
  virtual void visit(PrimBinaryLet &node) {
    visitNode(node.getParam<0>());
    visitNode(node.getParam<1>());
    nameMap.pop_back();
  }
  virtual void visit(PrimBinarySet &node) {
    auto name = node.getParam<0>()->getParam<0>();
    visitNode(node.getParam<1>());

    for (auto it = nameMap.rbegin(); it != nameMap.rend(); it++) {
      std::tuple<StringRef, Value*, Type*>& tup = *it;
      if (std::get<StringRef>(tup) == name) {
        Builder.CreateStore(V, std::get<Value*>(tup));
        break;
      }
    }
  }
  virtual void visit(PrimBinaryPlus &node) {
    visitNode(node.getParam<0>());
    auto a = V;
    visitNode(node.getParam<1>());
    auto b = V;
    V = Builder.CreateNSWAdd(a, b);
  }
  virtual void visit(PrimBinaryCmpLT &node) {
    visitNode(node.getParam<0>());
    auto a = V;
    visitNode(node.getParam<1>());
    auto b = V;
    V = Builder.CreateICmpSLT(a, b);
  }
  virtual void visit(PrimBinaryCmpGT &node) {
    visitNode(node.getParam<0>());
    auto a = V;
    visitNode(node.getParam<1>());
    auto b = V;
    V = Builder.CreateICmpSGT(a, b);
  }
  virtual void visit(PrimBinaryBegin &node) {
    auto exprs = node.getParam<0>();
    auto lastexpr = node.getParam<1>();

    for (auto expr : exprs) {
      visitNode(expr);
    }

    visitNode(lastexpr);
  }
  virtual void visit(PrimBinaryEqual &node) {
    visitNode(node.getParam<0>());
    auto a = V;
    visitNode(node.getParam<1>());
    auto b = V;
    V = Builder.CreateICmpEQ(a, b);
  }
  virtual void visit(PrimBinaryLogOr &node) {
    visitNode(node.getParam<0>());
    auto a = V;
    visitNode(node.getParam<1>());
    auto b = V;
    V = Builder.CreateLogicalOr(a, b);
  }
  virtual void visit(PrimBinaryMinus &node) {
    visitNode(node.getParam<0>());
    auto a = V;
    visitNode(node.getParam<1>());
    auto b = V;
    V = Builder.CreateNSWSub(a, b);
  }
  virtual void visit(PrimBinaryWhile &node) {
    BasicBlock *bbcurr = Builder.GetInsertBlock();
    BasicBlock *bbcond = BasicBlock::Create(M->getContext(), "while.cond"+std::to_string(numwhile), bbcurr->getParent());
    BasicBlock *bbbody = BasicBlock::Create(M->getContext(), "while.body"+std::to_string(numwhile), bbcurr->getParent());
    BasicBlock *bbnew = BasicBlock::Create(M->getContext(), "while.after"+std::to_string(numwhile++), bbcurr->getParent());
    
    Builder.CreateBr(bbcond);
    Builder.SetInsertPoint(bbcond);
    visitNode(node.getParam<0>());
    Builder.CreateCondBr(V, bbbody, bbnew);

    Builder.SetInsertPoint(bbbody);
    visitNode(node.getParam<1>());
    Builder.CreateBr(bbcond);

    Builder.SetInsertPoint(bbnew);
  }
  virtual void visit(PrimBinaryCmpLTE &node) {
    visitNode(node.getParam<0>());
    auto a = V;
    visitNode(node.getParam<1>());
    auto b = V;
    V = Builder.CreateICmpSLE(a, b);
  }
  virtual void visit(PrimBinaryCmpGTE &node) {
    visitNode(node.getParam<0>());
    auto a = V;
    visitNode(node.getParam<1>());
    auto b = V;
    V = Builder.CreateICmpSGE(a, b);
  }
  virtual void visit(PrimBinaryLogAnd &node) {
    visitNode(node.getParam<0>());
    auto a = V;
    visitNode(node.getParam<1>());
    auto b = V;
    V = Builder.CreateLogicalAnd(a, b);
  }
  virtual void visit(PrimBinaryVecRef &node) {
    visitNode(node.getParam<0>());
    Value *arrptr = V;
    
    std::size_t index = node.getParam<1>()->getValue();
    std::size_t arrlen = node.getParam<0>()->typeInfo->getNumVecChildren();

    V = Builder.CreateGEP(llvm::ArrayType::get(Int64Ty, arrlen), arrptr, {Int32Zero, ConstantInt::get(Int32Ty, index)});
    V = Builder.CreateLoad(Int64Ty, V);
    if (node.typeInfo->isType(TypeBool)) {
      V = Builder.CreateIntCast(V, Int1Ty, false);
    }
    if (node.typeInfo->isType(TypeVec)) {
      V = Builder.CreateIntToPtr(V, PtrTy);
    }
    if (node.typeInfo->isType(TypeInt)) {
      V = Builder.CreateIntCast(V, Int32Ty, true);
    }
    return;
  }

  virtual void visit(PrimTernaryVecSet &node) {
    visitNode(node.getParam<0>());
    Value *arrptr = V;
    
    std::size_t index = node.getParam<1>()->getValue();
    std::size_t arrlen = node.getParam<0>()->typeInfo->getNumVecChildren();

    visitNode(node.getParam<2>());
    
    if (V->getType() == Int1Ty) {
      V = Builder.CreateIntCast(V, Int64Ty, false);
    }
    if (V->getType() == PtrTy) {
      V = Builder.CreatePtrToInt(V, Int64Ty);
    }
    if (V->getType() == Int32Ty) {
      V = Builder.CreateIntCast(V, Int64Ty, true);
    }
    Value *val = V;
    V = Builder.CreateGEP(llvm::ArrayType::get(Int64Ty, arrlen), arrptr, {Int32Zero, ConstantInt::get(Int32Ty, index)});
    Builder.CreateStore(val, V);
    return;
  }
  virtual void visit(PrimTernaryIf &node) {
    visitNode(node.getParam<0>());
    Value *E1 = V;
    
    BasicBlock *bbcurr = Builder.GetInsertBlock();
    BasicBlock *bbtrue = BasicBlock::Create(M->getContext(), "if.true"+std::to_string(numif), bbcurr->getParent());
    BasicBlock *bbfalse = BasicBlock::Create(M->getContext(), "if.false"+std::to_string(numif), bbcurr->getParent());
    BasicBlock *bbnew = BasicBlock::Create(M->getContext(), "if.after"+std::to_string(numif++), bbcurr->getParent());
    Builder.CreateCondBr(E1, bbtrue, bbfalse);
    
    Builder.SetInsertPoint(bbtrue);
    visitNode(node.getParam<1>());
    Value *E2 = V;
    Builder.CreateBr(bbnew);
    BasicBlock *bbaftertrue = Builder.GetInsertBlock();

    Builder.SetInsertPoint(bbfalse);
    visitNode(node.getParam<2>());
    Value *E3 = V;
    Builder.CreateBr(bbnew);
    BasicBlock *bbafterfalse = Builder.GetInsertBlock();

    Builder.SetInsertPoint(bbnew);
    PHINode* phi;
    Type *phiType;
    if (node.typeInfo->isType(TypeBool)) {
      phiType = Int1Ty;
    }
    if (node.typeInfo->isType(TypeInt)) {
      phiType = Int32Ty;
    }
    phi = Builder.CreatePHI(phiType, 2);

    phi->addIncoming(E2, bbaftertrue);
    phi->addIncoming(E3, bbafterfalse);

    V = phi;
    
    return;
  }

  virtual void visit(LiteralInt &node) {
    V = ConstantInt::get(Int32Ty, node.getValue(), true);
  };
  virtual void visit(LiteralBool &node) {
    V = node.getValue() ? Builder.getTrue() : Builder.getFalse();
  };
  virtual void visit(LiteralVoid &node) {}
  virtual void visit(LiteralVector &node) {
    auto exprs = node.getValue();
    auto arrType = llvm::ArrayType::get(Int64Ty, exprs.size());
    auto arrPtr = Builder.CreateAlloca(arrType, nullptr, "vec"+std::to_string(numvec++));

    std::size_t count = 0;
    for (auto expr : exprs) {
      visitNode(expr);
      if (V->getType() == Int1Ty) {
        V = Builder.CreateIntCast(V, Int64Ty, false);
      }
      if (V->getType() == PtrTy) {
        V = Builder.CreatePtrToInt(V, Int64Ty);
      }
      if (V->getType() == Int32Ty) {
        V = Builder.CreateIntCast(V, Int64Ty, true);
      }
      Builder.CreateStore(V, Builder.CreateGEP(arrType, arrPtr, {Int32Zero, ConstantInt::get(Int32Ty, count++)}));
    }

    V = arrPtr;
  }
};
}; // namespace

void CodeGen::compile(AST *Tree) {
  ToIRVisitor ToIR(M);
  ToIR.run(Tree);
}
