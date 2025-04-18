#include "llracket/Sema/Sema.h"
#include "llvm/ADT/StringSet.h"
#include "llvm/Support/raw_ostream.h"
#include <vector>
#include <deque>
#include <iostream>

namespace {
class ProgramCheck : public ASTVisitorCRTP<ProgramCheck> {
  using enum NodeType::TypeFlags;
  
  std::deque<std::string> callstack;
  std::map<llvm::StringRef, NodeType*> funcContext;
  std::vector<std::vector<std::pair<StringRef, NodeType*>>> varContext;

  NodeType* searchVarContext(llvm::StringRef &name) {
    for (auto it = varContext.back().rbegin(); it != varContext.back().rend(); it++) {
      auto item = *it;
      if (item.first == name) {
        return item.second;
      }
    }
    return nullptr;
  }
  NodeType* searchFuncContext(llvm::StringRef &name) {
    if (funcContext.find(name) != funcContext.end()) {
      return funcContext.at(name);
    }
    return nullptr;
  }

public:
  ProgramCheck() { varContext.push_back({}); }
  virtual ~ProgramCheck() {}
  enum ErrorCode { ErrorNone, ErrorTypeMismatch, ErrorUndefinedVar, ErrorBranchTypeMismatch, ErrorAmbiguousType, ErrorUnexpectedASTNode, ErrorIndexOutOfBounds, ErrorUndefinedFunc, ErrorDisallowedVarName, EnumErrorCount };
  std::string errorString[EnumErrorCount] = {
    "ErrorNone",
    "ErrorTypeMismatch",
    "ErrorUndefinedVar",
    "ErrorBranchTypeMismatch",
    "ErrorAmbiguousType",
    "ErrorUnexpectedASTNode",
    "ErrorIndexOutOfBounds",
    "ErrorUndefinedFunc",
    "ErrorDisallowedVarName",
  };

  [[noreturn]] void raiseError(ErrorCode err) {
    std::cerr << "Encountered error while peforming semantic analysis: " << errorString[err] << std::endl;
    std::cerr << "Traceback:" << std::endl;

    std::uint64_t count = 0;
    while (!callstack.empty()) {
      std::cerr << "\t" << "#" << count++ << "\t" << callstack.front() << std::endl;
      callstack.pop_front();
    }

    throw std::runtime_error(errorString[err]);
  }

  NodeType *visitNode(AST *node) {
    callstack.push_back(node->name);
    NodeType *S = nullptr;
    if (auto n = llvm::dyn_cast<Program>(node)) { S = n->accept(*this); }

    if (auto n = llvm::dyn_cast<LiteralInt>(node)) { S = n->accept(*this); }
    if (auto n = llvm::dyn_cast<LiteralBool>(node)) { S = n->accept(*this); }
    if (auto n = llvm::dyn_cast<LiteralVoid>(node)) { S = n->accept(*this); }
    if (auto n = llvm::dyn_cast<LiteralVector>(node)) { S = n->accept(*this); }
    
    if (auto n = llvm::dyn_cast<PrimNullaryRead>(node)) { S = n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimNullaryTypeInt>(node)) { S = n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimNullaryTypeBool>(node)) { S = n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimNullaryTypeVoid>(node)) { S = n->accept(*this); }

    if (auto n = llvm::dyn_cast<PrimUnaryMinus>(node)) { S = n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimUnaryLogNot>(node)) { S = n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimUnaryVecLen>(node)) { S = n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimUnaryVarRef>(node)) { S = n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimUnaryTypeVec>(node)) { S = n->accept(*this); }
    
    if (auto n = llvm::dyn_cast<PrimBinaryVarDef>(node)) { S = n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimBinaryLet>(node)) { S = n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimBinarySet>(node)) { S = n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimBinaryPlus>(node)) { S = n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimBinaryCmpLT>(node)) { S = n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimBinaryCmpGT>(node)) { S = n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimBinaryBegin>(node)) { S = n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimBinaryEqual>(node)) { S = n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimBinaryLogOr>(node)) { S = n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimBinaryMinus>(node)) { S = n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimBinaryWhile>(node)) { S = n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimBinaryCmpLTE>(node)) { S = n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimBinaryCmpGTE>(node)) { S = n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimBinaryLogAnd>(node)) { S = n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimBinaryVecRef>(node)) { S = n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimBinaryTypeFunc>(node)) { S = n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimBinaryFuncRef>(node)) { S = n->accept(*this); }
    
    if (auto n = llvm::dyn_cast<PrimTernaryVecSet>(node)) { S = n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimTernaryIf>(node)) { S = n->accept(*this); }
    if (auto n = llvm::dyn_cast<PrimTernaryFuncDef>(node)) { S = n->accept(*this); }

    if (S == nullptr) {
      raiseError(ErrorUnexpectedASTNode);
    }
    
    callstack.pop_back();
    return S;
  }

  // #undef visitNode
  // #define visitNode(param) (std::cerr << "Calling FunctionName from " << __FUNCTION__ << ":" << __LINE__ << std::endl, visitNodeTemp(param))

  void isOrRaise(NodeType *S, NodeType::TypeFlags t) {
    if (!S->isType(t)) {
      raiseError(ErrorTypeMismatch);
    }
  }

  void ensureOrRaise(NodeType *S, NodeType::TypeFlags t) {
    if (!S->ensure(new NodeType(t))) {
      raiseError(ErrorTypeMismatch);
    }
  }

  void ensureOrRaise(NodeType *S1, NodeType *S2, bool allowAmbiguity = false) {
    if (!NodeType::mutuallyEnsure(S1, S2, allowAmbiguity)) {
      raiseError(ErrorBranchTypeMismatch);
    }
  }

  void ifAmbigRaise(NodeType *S) {
    if (NodeType::isAmbiguous(S)) {
      raiseError(ErrorAmbiguousType);
    }
  }

  virtual NodeType *visit(Program &node) {
    for (auto it : node.Funcs) {
      auto funcnode = llvm::dyn_cast<PrimTernaryFuncDef>(it.second);
      NodeType* nt = initalFuncVisit(*funcnode);
      funcnode->typeInfo = nt;
      funcContext.insert({it.first, nt});
    }
    for (auto it : node.Funcs) {
      visitNode(it.second);
    }
    auto nt = visitNode(node.getExpr());
    ifAmbigRaise(nt);
    if (nt->match(new NodeType(TypeUndefined))) {
      raiseError(ErrorTypeMismatch);
    }
    return nt;
  }

  virtual NodeType *visit(LiteralInt &node) { return new NodeType(TypeInt); }
  virtual NodeType *visit(LiteralBool &node) { return new NodeType(TypeBool); }
  virtual NodeType *visit(LiteralVoid &node) { return new NodeType(TypeVoid); }
  virtual NodeType *visit(LiteralVector &node) {
    NodeType* nt = new NodeType(TypeVec);
    auto children = node.getValue();
    nt->setNumVecChildren(children.size());
    
    for (std::size_t i = 0; i < children.size(); i++) {
      nt->setVecChildType(i, visitNode(children[i]));
      ifAmbigRaise(nt->getVecChildType(i));
      if (nt->getVecChildType(i)->isType(TypeVoid)) {
        raiseError(ErrorTypeMismatch);
      }
    }

    return nt;
  }

  virtual NodeType *visit(PrimNullaryRead) {
    if (callstack.size() >= 3) {
      callstack.pop_back();
      if (callstack.back() == PrimBinaryOpNameVarDef) {
        callstack.pop_back();
        if (callstack.back() == PrimBinaryOpNameLet) {
          callstack.push_back(PrimBinaryOpNameVarDef);
          callstack.push_back(PrimNullaryOpNameRead);
          return new NodeType(TypeInt);
        }
        callstack.push_back(PrimBinaryOpNameVarDef);
      }
      else {
        callstack.push_back(PrimNullaryOpNameRead);
      }
    } 
    return new NodeType(TypeInt | TypeBool);
  }
  virtual NodeType *visit(PrimNullaryTypeInt) { return new NodeType(TypeInt); }
  virtual NodeType *visit(PrimNullaryTypeBool) { return new NodeType(TypeBool); }
  virtual NodeType *visit(PrimNullaryTypeVoid) { return new NodeType(TypeVoid); }

  virtual NodeType *visit(PrimUnaryMinus &node) {
    ensureOrRaise(visitNode(node.getParam<0>()), TypeInt);
    return new NodeType(TypeInt);
  }
  virtual NodeType *visit(PrimUnaryLogNot &node) {
    ensureOrRaise(visitNode(node.getParam<0>()), TypeBool);
    return new NodeType(TypeBool);
  }
  virtual NodeType *visit(PrimUnaryVecLen &node) {
    auto vec = node.getParam<0>();
    isOrRaise(visitNode(vec), TypeVoid);
    return new NodeType(TypeInt);
  }
  virtual NodeType *visit(PrimUnaryVarRef &node) {
    auto name = node.getParam<0>();
    auto type = searchVarContext(name);
    if (type == nullptr) {
      type = searchFuncContext(name);
      if (type == nullptr) {
        raiseError(ErrorUndefinedVar);
      }
    }
    return new NodeType(type);
  }
  virtual NodeType *visit(PrimUnaryTypeVec &node) {
    NodeType* nt = new NodeType(TypeVec);
    auto children = node.getParam<0>();
    nt->setNumVecChildren(children.size());
    
    for (std::size_t i = 0; i < children.size(); i++) {
      nt->setVecChildType(i, visitNode(children[i]));
      if (nt->getVecChildType(i)->isType(TypeVoid)) {
        raiseError(ErrorTypeMismatch);
      }
    }

    return nt;
  }

  virtual NodeType *visit(PrimBinaryVarDef &node) {
    auto name = node.getParam<0>();
    if (searchFuncContext(name)) {
      raiseError(ErrorDisallowedVarName);
    }
    auto data = visitNode(node.getParam<1>());
    ifAmbigRaise(data);
    varContext.back().emplace_back(name, data);
    return new NodeType(data);
  }
  virtual NodeType *visit(PrimBinaryLet &node) {
    visitNode(node.getParam<0>());
    auto body = visitNode(node.getParam<1>());
    varContext.back().pop_back();
    return body;
  }
  virtual NodeType *visit(PrimBinarySet &node) {
    auto var = visitNode(node.getParam<0>());
    auto data = visitNode(node.getParam<1>());
    ensureOrRaise(var, data);
    return new NodeType(TypeVoid);
  }
  virtual NodeType *visit(PrimBinaryPlus &node) {
    auto a = visitNode(node.getParam<0>());
    ensureOrRaise(a, TypeInt);
    auto b = visitNode(node.getParam<1>());
    ensureOrRaise(b, TypeInt);
    return new NodeType(TypeInt);
  }
  virtual NodeType *visit(PrimBinaryCmpLT &node) {
    auto a = visitNode(node.getParam<0>());
    ensureOrRaise(a, TypeInt);
    auto b = visitNode(node.getParam<1>());
    ensureOrRaise(b, TypeInt);
    return new NodeType(TypeBool);
  }
  virtual NodeType *visit(PrimBinaryCmpGT &node) {
    auto a = visitNode(node.getParam<0>());
    ensureOrRaise(a, TypeInt);
    auto b = visitNode(node.getParam<1>());
    ensureOrRaise(b, TypeInt);
    return new NodeType(TypeBool);
  }
  virtual NodeType *visit(PrimBinaryBegin &node) {
    auto children = node.getParam<0>();
    for (auto child : children) {
      ifAmbigRaise(visitNode(child));
    }
    return visitNode(node.getParam<1>());
  }
  virtual NodeType *visit(PrimBinaryEqual &node) {
    auto a = visitNode(node.getParam<0>());
    auto b = visitNode(node.getParam<1>());
    ensureOrRaise(a, b);
    ifAmbigRaise(a);
    return new NodeType(TypeBool);
  }
  virtual NodeType *visit(PrimBinaryLogOr &node) {
    auto a = visitNode(node.getParam<0>());
    ensureOrRaise(a, TypeBool);
    auto b = visitNode(node.getParam<1>());
    ensureOrRaise(b, TypeBool);
    return new NodeType(TypeBool);
  }
  virtual NodeType *visit(PrimBinaryMinus &node) {
    auto a = visitNode(node.getParam<0>());
    ensureOrRaise(a, TypeInt);
    auto b = visitNode(node.getParam<1>());
    ensureOrRaise(b, TypeInt);
    return new NodeType(TypeInt);
  }
  virtual NodeType *visit(PrimBinaryWhile &node) {
    auto cond = visitNode(node.getParam<0>());
    auto body = visitNode(node.getParam<1>());
    ensureOrRaise(cond, TypeBool);
    ifAmbigRaise(body);
    return new NodeType(TypeVoid);
  }
  virtual NodeType *visit(PrimBinaryCmpLTE &node) {
    auto a = visitNode(node.getParam<0>());
    ensureOrRaise(a, TypeInt);
    auto b = visitNode(node.getParam<1>());
    ensureOrRaise(b, TypeInt);
    return new NodeType(TypeBool);
  }
  virtual NodeType *visit(PrimBinaryCmpGTE &node) {
    auto a = visitNode(node.getParam<0>());
    ensureOrRaise(a, TypeInt);
    auto b = visitNode(node.getParam<1>());
    ensureOrRaise(b, TypeInt);
    return new NodeType(TypeBool);
  }
  virtual NodeType *visit(PrimBinaryLogAnd &node) {
    auto a = visitNode(node.getParam<0>());
    ensureOrRaise(a, TypeBool);
    auto b = visitNode(node.getParam<1>());
    ensureOrRaise(b, TypeBool);
    return new NodeType(TypeBool);
  }
  virtual NodeType *visit(PrimBinaryVecRef &node) {
    auto vec = visitNode(node.getParam<0>());
    isOrRaise(vec, TypeVec);
    auto idx = node.getParam<1>()->getValue();
    if ((idx < 0) || (static_cast<std::size_t>(idx) >= vec->getNumVecChildren())) {
      raiseError(ErrorIndexOutOfBounds);
    }
    return new NodeType(vec->getVecChildType(idx));
  }
  virtual NodeType *visit(PrimBinaryTypeFunc &node) {
    NodeType* nt = new NodeType(TypeFunc);
    auto children = node.getParam<0>();
    nt->setNumFuncParams(children.size());
    
    for (std::size_t i = 0; i < children.size(); i++) {
      nt->setFuncParamType(i, visitNode(children[i]));
      ifAmbigRaise(nt->getFuncParamType(i));
    }

    auto rettype = visitNode(node.getParam<1>());
    nt->setFuncRetType(rettype);

    return nt;
  }
  virtual NodeType *visit(PrimBinaryFuncRef &node) {
    NodeType *functype = visitNode(node.getParam<0>());
    if (functype == nullptr) {
      raiseError(ErrorUndefinedFunc);
    }
    auto funcparams = node.getParam<1>();
    for (std::size_t i = 0; i < funcparams.size(); i++) {
      ensureOrRaise(visitNode(funcparams[i]), functype->getFuncParamType(i));
    }
    return new NodeType(functype->getFuncRetType());
  }

  virtual NodeType *visit(PrimTernaryVecSet &node) {
    auto vec = visitNode(node.getParam<0>());
    isOrRaise(vec, TypeVec);
    auto idx = node.getParam<1>()->getValue();
    if ((idx < 0) || (static_cast<std::size_t>(idx) >= vec->getNumVecChildren())) {
      raiseError(ErrorIndexOutOfBounds);
    }
    auto data = visitNode(node.getParam<2>());
    ensureOrRaise(vec->getVecChildType(idx), data);
    return new NodeType(TypeVoid);
  }
  virtual NodeType *visit(PrimTernaryIf &node) {
    auto cond = visitNode(node.getParam<0>());
    ensureOrRaise(cond, TypeBool);
    auto br1 = visitNode(node.getParam<1>());
    auto br2 = visitNode(node.getParam<2>());
    ensureOrRaise(br1, br2, true);
    // We do this to allow ambiguous if's to be resolved later.
    // For example (+ (if (eq? 3 4) (read) (read)) 5) can only
    // be resolved when we return to the '+' AST node.
    node.getParam<2>()->typeInfo = br1;
    return br1;
  }
  virtual NodeType *initalFuncVisit(PrimTernaryFuncDef &node) {
    NodeType *nt = new NodeType(TypeFunc);
    auto params = node.getParam<0>();
    nt->setNumFuncParams(params.size());
    std::unordered_set<std::string> paramnames;
    for (std::size_t i = 0; i < params.size(); i++) {
      auto paramname = params[i]->getParam<0>();
      if (paramnames.find(paramname.str()) != paramnames.end()) {
        raiseError(ErrorDisallowedVarName);
      }
      paramnames.insert(paramname.str());
      nt->setFuncParamType(i, visitNode(params[i]->getParam<1>()));
      ifAmbigRaise(nt->getFuncParamType(i));
      if (nt->getFuncParamType(i)->isType(TypeVoid)) {
        raiseError(ErrorTypeMismatch);
      }
    }
    paramnames.clear();
    auto rettype = visitNode(node.getParam<1>()->getParam<1>());
    nt->setFuncRetType(rettype);
    return nt;
  }
  virtual NodeType *visit(PrimTernaryFuncDef &node) {
    auto params = node.getParam<0>();
    for (std::size_t i = 0; i < params.size(); i++) {
      auto paramname = params[i]->getParam<0>();
      if (searchFuncContext(paramname)) {
        raiseError(ErrorDisallowedVarName);
      }
    }
    auto rettype = node.typeInfo->getFuncRetType();
    varContext.push_back({});
    for (std::size_t i = 0; i < params.size(); i++) {
      auto paramname = params[i]->getParam<0>();
      varContext.back().push_back({paramname, node.typeInfo->getFuncParamType(i)});
    }
    auto body = visitNode(node.getParam<2>());
    ensureOrRaise(rettype, body);
    varContext.pop_back();
    return node.typeInfo;
  }
};
} // namespace

bool Sema::semantic(AST *Tree) {
  if (!Tree)
    return false;
  ProgramCheck Check;
  static_cast<Program*>(Tree)->accept(Check);
  return true;
}
