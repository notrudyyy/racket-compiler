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
  std::map<StringRef, std::pair<Value*, FunctionType*>> funcMap;
  std::vector<std::vector<std::tuple<StringRef, Value*, Type*>>> nameMap;
  std::uint64_t numif = 0;
  std::uint64_t numvar = 0;
  std::uint64_t numwhile = 0;
  std::uint64_t numvec = 0;
  std::uint64_t numfunc = 0;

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
    nameMap.push_back({});
  }

  void visitNode(AST *node) {
    if (auto n = llvm::dyn_cast<Program>(node)) { n->accept(*this); }

    if (auto n = llvm::dyn_cast<LiteralInt>(node)) { n->accept(*this); }
    if (auto n = llvm::dyn_cast<LiteralBool>(node)) { n->accept(*this); }
    if (auto n = llvm::dyn_cast<LiteralVoid>(node)) { n->accept(*this); }
    if (auto n = llvm::dyn_cast<LiteralVector>(node)) { n->accept(*this); }
    
    if (auto n = llvm::dyn_cast<PrimNullaryRead>(node)) { n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimNullaryTypeInt>(node)) { n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimNullaryTypeBool>(node)) { n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimNullaryTypeVoid>(node)) { n->accept(*this); }

    if (auto n = llvm::dyn_cast<PrimUnaryMinus>(node)) { n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimUnaryLogNot>(node)) { n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimUnaryVecLen>(node)) { n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimUnaryVarRef>(node)) { n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimUnaryTypeVec>(node)) { n->accept(*this); }
    
    if (auto n = llvm::dyn_cast<PrimBinaryVarDef>(node)) { n->accept(*this); }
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
    if (auto n = llvm::dyn_cast<PrimBinaryVecRef>(node)) { n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimBinaryTypeFunc>(node)) { n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimBinaryFuncRef>(node)) { n->accept(*this); }
    
    if (auto n = llvm::dyn_cast<PrimTernaryVecSet>(node)) { n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimTernaryIf>(node)) { n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimTernaryFuncDef>(node)) { n->accept(*this); }
  }

  void castToNodeType(NodeType *nt) {
    if (nt->isType(TypeBool)) {
      V = Builder.CreateIntCast(V, Int1Ty, false);
    }
    if (nt->isType(TypeVec) || nt->isType(TypeFunc)) {
      V = Builder.CreateIntToPtr(V, PtrTy);
    }
    if (nt->isType(TypeInt)) {
      V = Builder.CreateIntCast(V, Int32Ty, true);
    }
    if (nt->isType(TypeVoid)) {
      V = PoisonValue::get(Int32Ty);
    }
  }

  FunctionType* getFuncType(NodeType *nt) {
    auto funcrettype = nt->getFuncRetType();
    std::vector<llvm::Type*> paramtypes;
    for (std::size_t i = 0; i < nt->getNumFuncParams(); i++) {
      auto paramtype = nt->getFuncParamType(i);
      paramtypes.push_back(nodeTypeToLLVMType(paramtype));
    }
    llvm::Type* funcretty = nodeTypeToLLVMType(funcrettype);
    return FunctionType::get(funcretty, paramtypes, false);
  }

  Type *nodeTypeToLLVMType(NodeType *nt, bool descriptive=false) {
    Type *lltype;
    if (nt->isType(TypeInt)) {
      lltype = Int32Ty;
    } else if (nt->isType(TypeBool)) {
      lltype = Int1Ty;
    } else if (nt->isType(TypeVoid)) {
      lltype = VoidTy;
    } else {
      if (!descriptive) {
        lltype = PtrTy;
      }
      else if (nt->isType(TypeVec)) {
        lltype = ArrayType::get(Int64Ty, nt->getNumVecChildren());
      }
      else {
        lltype = getFuncType(nt);
      }
    }
    return lltype;
  }

  void run(AST *Tree) {
    visitNode(Tree);
    if (Tree->typeInfo->match(new NodeType(TypeInt | TypeBool))) {
      FunctionType *WriteFnTy = FunctionType::get(VoidTy, {nodeTypeToLLVMType(Tree->typeInfo)}, false);
      Function *WriteFn = Function::Create(
          WriteFnTy, GlobalValue::ExternalLinkage, Tree->typeInfo->isType(TypeInt) ? "write_int" : "write_bool", M);
      Builder.CreateCall(WriteFnTy, WriteFn, {V});
    }
    Builder.CreateRet(Int32Zero);
  }

  virtual void visit(Program &node) {
    for (auto func : node.Funcs) {
      initialFuncVisit(*llvm::dyn_cast<PrimTernaryFuncDef>(func.second));
    }
    for (auto func : node.Funcs) {
      visitNode(func.second);
    }
    FunctionType *MainFty = FunctionType::get(Int32Ty, {Int32Ty, PtrTy}, false);
    Function *MainFn =
        Function::Create(MainFty, GlobalValue::ExternalLinkage, "main", M);
    BasicBlock *BB = BasicBlock::Create(M->getContext(), "entry", MainFn);
    Builder.SetInsertPoint(BB);
    visitNode(node.getExpr());
  }

  virtual void visit(PrimNullaryRead &node) {
    Function *ReadFn;
    if ((ReadFn = M->getFunction("read_value")) == nullptr) {
      FunctionType *ReadFty = FunctionType::get(node.typeInfo->isType(TypeInt) ? Int32Ty : Int1Ty, {Int32Ty}, false);
      ReadFn = Function::Create(ReadFty, GlobalValue::ExternalLinkage,
                                "read_value", M);
    }
    V = Builder.CreateCall(ReadFn, {ConstantInt::get(Int32Ty, node.typeInfo->isType(TypeInt) ? 0 : 1, true)});
  }
  virtual void visit(PrimNullaryTypeInt &node) {}
  virtual void visit(PrimNullaryTypeBool &node) {}
  virtual void visit(PrimNullaryTypeVoid &node) {}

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
    for (auto it = nameMap.back().rbegin(); it != nameMap.back().rend(); it++) {
      std::tuple<StringRef, Value*, Type*>& tup = *it;
      if (std::get<StringRef>(tup) == name) {
        V = Builder.CreateLoad(std::get<Type*>(tup), std::get<Value*>(tup));
        return;
      }
    }
    for (auto it = funcMap.begin(); it != funcMap.end(); it++) {
      auto funcinfo = *it;
      if (funcinfo.first == name) {
        V = funcinfo.second.first;
        return;
      }
    }
  }
  virtual void visit(PrimUnaryVecLen &node) {
    visitNode(node.getParam<0>());
    V = ConstantInt::get(Int32Ty, node.typeInfo->getNumVecChildren());
  }
  virtual void visit(PrimUnaryTypeVec &node) {}

  virtual void visit(PrimBinaryVarDef &node) {
    auto name = node.getParam<0>();
    auto data = node.getParam<1>();
    
    visitNode(data);
    Value *varVal = V;
    Type *varType = nodeTypeToLLVMType(data->typeInfo);
    if (varType == VoidTy) {
      varVal = PoisonValue::get(Int32Ty);
      varType = varVal->getType();
    }
    
    auto ptr = Builder.CreateAlloca(varType, nullptr, "var"+std::to_string(numvar++));
    Builder.CreateStore(varVal, ptr);
    nameMap.back().emplace_back(name, ptr, varType);
    V = PoisonValue::get(Int32Ty);
  }
  virtual void visit(PrimBinaryLet &node) {
    visitNode(node.getParam<0>());
    visitNode(node.getParam<1>());
    nameMap.back().pop_back();
  }
  virtual void visit(PrimBinarySet &node) {
    auto name = node.getParam<0>()->getParam<0>();
    visitNode(node.getParam<1>());

    for (auto it = nameMap.back().rbegin(); it != nameMap.back().rend(); it++) {
      std::tuple<StringRef, Value*, Type*>& tup = *it;
      if (std::get<StringRef>(tup) == name) {
        Builder.CreateStore(V, std::get<Value*>(tup));
        break;
      }
    }
    V = PoisonValue::get(Int32Ty);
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
    V = PoisonValue::get(Int32Ty);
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
    castToNodeType(node.typeInfo);
  }
  virtual void visit(PrimBinaryTypeFunc &node) {}
  virtual void visit(PrimBinaryFuncRef &node) {
    std::vector<Value*> paramVals;
    for (auto param : node.getParam<1>()) {
      visitNode(param);
      paramVals.push_back(V);
    }
    FunctionType* functype = static_cast<FunctionType*>(nodeTypeToLLVMType(node.getParam<0>()->typeInfo, true));
    visitNode(node.getParam<0>());
    Builder.CreateCall(functype, V, paramVals);
  }

  virtual void visit(PrimTernaryVecSet &node) {
    visitNode(node.getParam<0>());
    Value *arrptr = V;
    
    std::size_t index = node.getParam<1>()->getValue();
    std::size_t arrlen = node.getParam<0>()->typeInfo->getNumVecChildren();

    visitNode(node.getParam<2>());
    castToNodeType(node.getParam<2>()->typeInfo);
    Value *val = V;
    V = Builder.CreateGEP(llvm::ArrayType::get(Int64Ty, arrlen), arrptr, {Int32Zero, ConstantInt::get(Int32Ty, index)});
    Builder.CreateStore(val, V);
    V = PoisonValue::get(Int32Ty);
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
  }
  virtual void initialFuncVisit(PrimTernaryFuncDef &node) {
    auto funcname = node.getParam<1>()->getParam<0>();
    auto functypeinfo = node.typeInfo;
    FunctionType *FuncTy = static_cast<FunctionType*>(nodeTypeToLLVMType(functypeinfo, true));
    Function *FnPtr = Function::Create(FuncTy, GlobalValue::ExternalLinkage, "func"+std::to_string(numfunc), M);
    funcMap[funcname] = {FnPtr, FuncTy};
  }
  virtual void visit(PrimTernaryFuncDef &node) {
    auto funcname = node.getParam<1>()->getParam<0>();
    auto funcinfo = funcMap[funcname];
    auto funcptr = static_cast<Function*>(funcinfo.first);

    BasicBlock *BB = BasicBlock::Create(M->getContext(), "func"+std::to_string(numfunc)+"entry", funcptr);
    Builder.SetInsertPoint(BB);
    nameMap.push_back({});
    std::size_t count = 0;
    for (auto funcarg = funcptr->arg_begin(); funcarg != funcptr->arg_end(); funcptr++) {
      auto funcargname = node.getParam<0>()[count++]->getParam<0>();
      nameMap.back().push_back({funcargname, funcarg, funcarg->getType()});
    }
    visitNode(node.getParam<2>());
    nameMap.pop_back();
  }

  virtual void visit(LiteralInt &node) {
    V = ConstantInt::get(Int32Ty, node.getValue(), true);
  }
  virtual void visit(LiteralBool &node) {
    V = node.getValue() ? Builder.getTrue() : Builder.getFalse();
  }
  virtual void visit(LiteralVoid &node) {
    V = PoisonValue::get(Int32Ty);
  }
  virtual void visit(LiteralVector &node) {
    auto exprs = node.getValue();
    auto arrType = llvm::ArrayType::get(Int64Ty, exprs.size());
    auto arrPtr = Builder.CreateAlloca(arrType, nullptr, "vec"+std::to_string(numvec++));

    std::size_t count = 0;
    for (auto expr : exprs) {
      visitNode(expr);
      castToNodeType(expr->typeInfo);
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
