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
  using enum SemaInfo::NodeType;

  ToIRVisitor(Module *M) : M(M), Builder(M->getContext()) {
    VoidTy = Type::getVoidTy(M->getContext());
    Int64Ty = Type::getInt64Ty(M->getContext());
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
    if (Tree->getNodeType() != TypeVoid) {
      FunctionType *WriteFnTy = FunctionType::get(VoidTy, {V->getType()}, false);
      Function *WriteFn = Function::Create(
          WriteFnTy, GlobalValue::ExternalLinkage, Tree->getNodeType() == TypeInt ? "write_int" : "write_bool", M);
      Builder.CreateCall(WriteFnTy, WriteFn, {V});
    }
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
    if (llvm::isa<Bool>(Node)) {
      Node.accept(*this);
      return;
    }
    if (llvm::isa<Void>(Node)) {
      Node.accept(*this);
      return;
    }
    if (llvm::isa<Begin>(Node)) {
      Node.accept(*this);
      return;
    }
  };

  virtual void visit(Prim &Node) override {
    if (Node.getOp() == tok::read) {
      Function *ReadFn;
      if ((ReadFn = M->getFunction("read_value")) == nullptr) {
        FunctionType *ReadFty = FunctionType::get(Node.getNodeType() == TypeInt ? Int32Ty : Int1Ty, {Int32Ty}, false);
        ReadFn = Function::Create(ReadFty, GlobalValue::ExternalLinkage,
                                  "read_value", M);
      }
      V = Builder.CreateCall(ReadFn, {ConstantInt::get(Int32Ty, Node.getNodeType() == TypeInt ? 0 : 1, true)});
      return;
    }
    if (Node.getOp() == tok::kw_set) {
      if (Node.getE1() and !Node.getE2()) {
        for (auto it = nameMap.rbegin(); it != nameMap.rend(); it++) {
          static_cast<Var*>(Node.getE1())->getValue()->accept(*this);
          std::tuple<StringRef, Value*, Type*>& tup = *it;
          if (std::get<StringRef>(tup) == static_cast<Var*>(Node.getE1())->getName()) {
            Builder.CreateStore(V, std::get<Value*>(tup));
            break;
          }
        }
    }
    }
    if (Node.getOp() == tok::minus || Node.getOp() == tok::log_not) {
      if (Node.getE1() and !Node.getE2()) {
        Node.getE1()->accept(*this);
        if (Node.getOp() == tok::minus) {
          V = Builder.CreateNSWNeg(V);
        } else if (Node.getOp() == tok::log_not) {
          V = Builder.CreateNot(V);
        }
        return;
      }
    }
    if (Node.getOp() == tok::kw_loop_while) {
      BasicBlock *bbcurr = Builder.GetInsertBlock();
      BasicBlock *bbcond = BasicBlock::Create(M->getContext(), "while.cond"+std::to_string(numwhile), bbcurr->getParent());
      BasicBlock *bbbody = BasicBlock::Create(M->getContext(), "while.body"+std::to_string(numwhile), bbcurr->getParent());
      BasicBlock *bbnew = BasicBlock::Create(M->getContext(), "while.after"+std::to_string(numwhile++), bbcurr->getParent());
      
      Builder.CreateBr(bbcond);
      Builder.SetInsertPoint(bbcond);
      Node.getE1()->accept(*this);
      Builder.CreateCondBr(V, bbbody, bbnew);

      Builder.SetInsertPoint(bbbody);
      Node.getE2()->accept(*this);
      Builder.CreateBr(bbcond);

      Builder.SetInsertPoint(bbnew);

      return;
    }
    if (Node.getOp() == tok::kw_cond_if) {
      Node.getE1()->accept(*this);
      Value *E1 = V;
      
      BasicBlock *bbcurr = Builder.GetInsertBlock();
      BasicBlock *bbtrue = BasicBlock::Create(M->getContext(), "if.true"+std::to_string(numif), bbcurr->getParent());
      BasicBlock *bbfalse = BasicBlock::Create(M->getContext(), "if.false"+std::to_string(numif), bbcurr->getParent());
      BasicBlock *bbnew = BasicBlock::Create(M->getContext(), "if.after"+std::to_string(numif++), bbcurr->getParent());
      Builder.CreateCondBr(E1, bbtrue, bbfalse);
      
      Builder.SetInsertPoint(bbtrue);
      Node.getE2()->accept(*this);
      Value *E2 = V;
      Builder.CreateBr(bbnew);
      BasicBlock *bbaftertrue = Builder.GetInsertBlock();

      Builder.SetInsertPoint(bbfalse);
      Node.getE3()->accept(*this);
      Value *E3 = V;
      Builder.CreateBr(bbnew);
      BasicBlock *bbafterfalse = Builder.GetInsertBlock();

      Builder.SetInsertPoint(bbnew);
      PHINode* phi;
      Type *phiType;
      if (Node.getNodeType() == TypeBool) {
        phiType = Int1Ty;
      }
      if (Node.getNodeType() == TypeInt) {
        phiType = Int32Ty;
      }
      phi = Builder.CreatePHI(phiType, 2);

      phi->addIncoming(E2, bbaftertrue);
      phi->addIncoming(E3, bbafterfalse);

      V = phi;
      
      return;
    }
    if (Node.getOp() == tok::kw_vec_len) {
      Node.getE1()->accept(*this);
      Value *arrptr = V;
      V = ConstantInt::get(Int32Ty, llvm::cast<ArrayType>(V)->getNumElements());
      return;
    }
    if (Node.getOp() == tok::kw_vec_ref) {
        Node.getE1()->accept(*this);
        Value *arrptr = V;
        
        uint index;
        llvm::cast<Int>(Node.getE2())->getValue().getAsInteger(10, index);
        
        uint arrlen = llvm::cast<Begin>(Node.getE1()->typeInfo->getVecPtr())->getExprs().size();
        assert(index < arrlen && index >= 0);

        V = Builder.CreateGEP(llvm::ArrayType::get(Int64Ty, arrlen), arrptr, {Int32Zero, ConstantInt::get(Int32Ty, index)});
        V = Builder.CreateLoad(Int64Ty, V);
        if (Node.getNodeType() == TypeBool) {
          V = Builder.CreateIntCast(V, Int1Ty, false);
        }
        if (Node.getNodeType() == TypeVec) {
          V = Builder.CreateIntToPtr(V, PtrTy);
        }
        if (Node.getNodeType() == TypeInt) {
          V = Builder.CreateIntCast(V, Int32Ty, true);
        }
        return;
    }
    if (Node.getOp() == tok::kw_vec_set) {
      Node.getE1()->accept(*this);
      Value *arrptr = V;
      
      uint index;
      llvm::cast<Int>(Node.getE2())->getValue().getAsInteger(10, index);

      uint arrlen = llvm::cast<Begin>(Node.getE1()->typeInfo->getVecPtr())->getExprs().size();
      assert(index < arrlen && index >= 0);
      
      Node.getE3()->accept(*this);
      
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
    if (Node.getOp() == tok::plus || Node.getOp() == tok::minus || Node.getOp() == tok::cmp_equal || Node.getOp() == tok::cmp_lt || Node.getOp() == tok::cmp_lte || Node.getOp() == tok::cmp_gt || Node.getOp() == tok::cmp_gte || Node.getOp() == tok::kw_let) {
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
      } else if (Node.getOp() == tok::kw_let) {
        nameMap.pop_back();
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

  virtual void visit(Void &Node) override {}

  virtual void visit(Var &Node) override {
    if (Node.getValue()) {
      Node.getValue()->accept(*this);
      Value *varVal = V;
      
      Type *varType = V->getType();      
      auto ptr = Builder.CreateAlloca(varType, nullptr, "var"+std::to_string(numvar++));
      Builder.CreateStore(varVal, ptr);
      nameMap.emplace_back(Node.getName(), ptr, varType);
    }

    for (auto it = nameMap.rbegin(); it != nameMap.rend(); it++) {
      std::tuple<StringRef, Value*, Type*>& tup = *it;
      if (std::get<StringRef>(tup) == Node.getName()) {
        V = Builder.CreateLoad(std::get<Type*>(tup), std::get<Value*>(tup));
        return;
      }
    }
  };

  virtual void visit(Begin& Node) override {
    auto exprs = Node.getExprs();
    auto lastexpr = Node.getLast();
    llvm::ArrayType *arrType = NULL;
    Value *arrPtr = NULL;

    if (lastexpr == NULL) {
      arrType = llvm::ArrayType::get(Int64Ty, exprs.size());
      arrPtr = Builder.CreateAlloca(arrType, nullptr, "vec"+std::to_string(numvec++));
    }

    uint count = 0;
    for (auto expr : exprs) {
      expr->accept(*this);
      if (lastexpr == NULL) {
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
    }

    if (lastexpr) {
      lastexpr->accept(*this);
    } else {
      V = arrPtr;
    }
  }
};
}; // namespace

void CodeGen::compile(AST *Tree) {
  ToIRVisitor ToIR(M);
  ToIR.run(Tree);
}
