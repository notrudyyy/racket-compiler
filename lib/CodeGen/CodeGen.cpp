#include "llracket/CodeGen/CodeGen.h"
#include "llvm/ADT/StringMap.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/LLVMContext.h"
#include "llvm/IR/Module.h"
#include "llvm/Support/raw_ostream.h"
#include <vector>

using namespace llvm;

namespace {
class ToIRVisitor : public ASTVisitor<void> {
  Module *M;
  IRBuilder<> Builder;
  Type *VoidTy;
  Type *Int32Ty;
  Type *Int1Ty;
  PointerType *PtrTy;
  Constant *Int32Zero;
  Value *V;
  // StringMap<Value *> nameMap;
  std::vector<std::pair<StringRef, Value*>> nameMap;
  std::uint64_t numif = 0;

public:
  using enum SemaInfo::NodeType;

  ToIRVisitor(Module *M) : M(M), Builder(M->getContext()) {
    VoidTy = Type::getVoidTy(M->getContext());
    Int32Ty = Type::getInt32Ty(M->getContext());
    Int1Ty = Type::getInt1Ty(M->getContext());
    PtrTy = PointerType::getUnqual(M->getContext());
    Int32Zero = ConstantInt::get(Int32Ty, 0, true);
  }

  void run(AST *Tree) {
    FunctionType *MainFty = FunctionType::get(Int32Ty, {Int32Ty, PtrTy}, false);
    Function *MainFn =
        Function::Create(MainFty, GlobalValue::ExternalLinkage, "main", M);
    BasicBlock *BB = BasicBlock::Create(M->getContext(), "entry", MainFn);
    Builder.SetInsertPoint(BB);
    Tree->accept(*this);

    FunctionType *WriteFnTy = FunctionType::get(VoidTy, {Int32Ty}, false);
    Function *WriteFn = Function::Create(
        WriteFnTy, GlobalValue::ExternalLinkage, "write_int", M);
    Builder.CreateCall(WriteFnTy, WriteFn, {V});
    Builder.CreateRet(Int32Zero);
  }

  virtual void visit(Program &Node) override { Node.getExpr()->accept(*this); };

  virtual void visit(Expr &Node) override {
    if (llvm::isa<Prim>(Node)) {
      Node.accept(*this);
      return;
    }
    if (llvm::isa<Int>(Node)) {
      Node.accept(*this);
      return;
    }
    if (llvm::isa<Var>(Node)) {
      Node.accept(*this);
      return;
    }
    if (llvm::isa<Let>(Node)) {
      Node.accept(*this);
      return;
    }
    if (llvm::isa<Bool>(Node)) {
      Node.accept(*this);
      return;
    }
    if (llvm::isa<If>(Node)) {
      Node.accept(*this);
      return;
    }
  };

  virtual void visit(Prim &Node) override {
    if (Node.getOp() == tok::read) {
      Function *ReadFn;
      if ((ReadFn = M->getFunction("read_int")) == nullptr) {
        FunctionType *ReadFty = FunctionType::get(Int32Ty, {PtrTy}, false);
        ReadFn = Function::Create(ReadFty, GlobalValue::ExternalLinkage,
                                  "read_int", M);
      }
      AllocaInst *ReadInput =
          Builder.CreateAlloca(PtrTy, nullptr, "read_input");
      V = Builder.CreateCall(ReadFn, {ReadInput});
      return;
    }
    if (Node.getOp() == tok::minus || Node.getOp() == tok::log_not) {
      if (Node.getE1() and !Node.getE2()) {
        Node.getE1()->accept(*this);
        if (Node.getOp() == tok::minus) {
          V = Builder.CreateNSWNeg(V);
        } else {
          V = Builder.CreateNot(V);
        }
        return;
      }
    }
    if (Node.getOp() == tok::plus || Node.getOp() == tok::minus || Node.getOp() == tok::cmp_equal || Node.getOp() == tok::cmp_lt || Node.getOp() == tok::cmp_lte || Node.getOp() == tok::cmp_gt || Node.getOp() == tok::cmp_gte || Node.getOp() == tok::log_and || Node.getOp() == tok::log_or) {
      Node.getE1()->accept(*this);
      Value *E1 = V;
      Node.getE2()->accept(*this);
      Value *E2 = V;
      if (Node.getOp() == tok::plus) {
        V = Builder.CreateNSWAdd(E1, E2);
      } else if (Node.getOp() == tok::minus) {
        V = Builder.CreateNSWSub(E1, E2);
      } else if (Node.getOp() == tok::cmp_equal) {
        V = Builder.CreateICmpEQ(E1, E2);
      } else if (Node.getOp() == tok::cmp_lt) {
        V = Builder.CreateICmpSLT(E1, E2);
      } else if (Node.getOp() == tok::cmp_lte) {
        V = Builder.CreateICmpSLE(E1, E2);
      } else if (Node.getOp() == tok::cmp_gt) {
        V = Builder.CreateICmpSGT(E1, E2);
      } else if (Node.getOp() == tok::cmp_gte) {
        V = Builder.CreateICmpSGE(E1, E2);
      } else if (Node.getOp() == tok::log_and) {
        V = Builder.CreateAnd(E1, E2);
      } else if (Node.getOp() == tok::log_or) {
        V = Builder.CreateOr(E1, E2);
      }
      return;
    }
  };

  virtual void visit(Int &Node) override {
    int Intval;
    Node.getValue().getAsInteger(10, Intval);
    V = ConstantInt::get(Int32Ty, Intval, true);
  };

  virtual void visit(Bool &Node) override {
    V = Node.getValue() ? Builder.getTrue() : Builder.getFalse();
  };

  virtual void visit(Var &Node) override {
    for (auto it = nameMap.rbegin(); it != nameMap.rend(); it++) {
      std::pair<StringRef, Value*>& pair = *it;
      if (pair.first == Node.getName()) {
        V = pair.second;
        return;
      }
    }
  };

  virtual void visit(Let &Node) override {
    Var *var = Node.getVar();
    var->getValue()->accept(*this);
    
    nameMap.emplace_back(var->getName(), V);
    Node.getEBody()->accept(*this);
    nameMap.pop_back();
    
    return;
  }

  virtual void visit(If &Node) override {
    Node.getE1()->accept(*this);
    Value *E1 = V;
    
    BasicBlock *bbcurr = Builder.GetInsertBlock();
    BasicBlock *bbtrue = BasicBlock::Create(M->getContext(), "if.true"+std::to_string(numif), bbcurr->getParent());
    BasicBlock *bbfalse = BasicBlock::Create(M->getContext(), "if.false"+std::to_string(numif), bbcurr->getParent());
    BasicBlock *bbnew = BasicBlock::Create(M->getContext(), "if.after"+std::to_string(numif), bbcurr->getParent());
    Builder.CreateCondBr(E1, bbtrue, bbfalse);
    
    Builder.SetInsertPoint(bbtrue);
    Node.getE2()->accept(*this);
    Value *E2 = V;
    Builder.CreateBr(bbnew);

    Builder.SetInsertPoint(bbfalse);
    Node.getE3()->accept(*this);
    Value *E3 = V;
    Builder.CreateBr(bbnew);

    Builder.SetInsertPoint(bbnew);
    PHINode* phi;
    llvm::Type *phiType;
    if (Node.getNodeType() == TypeBool) {
      phiType = Int1Ty;
    }
    if (Node.getNodeType() == TypeInt) {
      phiType = Int32Ty;
    }
    phi = Builder.CreatePHI(phiType, 2);

    phi->addIncoming(E2, bbtrue);
    phi->addIncoming(E3, bbfalse);

    V = phi;

    numif++;
    
    return;
  }
};
}; // namespace

void CodeGen::compile(AST *Tree) {
  ToIRVisitor ToIR(M);
  ToIR.run(Tree);
}
