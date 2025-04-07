#include "llracket/Sema/Sema.h"
#include "llvm/ADT/StringSet.h"
#include "llvm/Support/raw_ostream.h"
#include <vector>

namespace {
class ProgramCheck : public ASTVisitor<SemaInfo> {
  std::vector<std::pair<StringRef, SemaInfo::NodeType>> Context;
  bool HasStupidError;

public:
  using enum SemaInfo::NodeType;
  using enum SemaInfo::ErrorCode;

  ProgramCheck() : HasStupidError(false) {}

  bool hasError() { return HasStupidError; }

  virtual SemaInfo visit(Program &Node) override {
    if (llvm::isa<Program>(Node)) {
      return Node.getExpr()->accept(*this);
    }
    HasStupidError = true;
    return SemaInfo(TypeUndefined);
  };

  virtual SemaInfo visit(Expr &Node) override {
    if (llvm::isa<Prim>(Node)) {
      return Node.accept(*this);
    }
    if (llvm::isa<Int>(Node)) {
      return Node.accept(*this);
    }
    if (llvm::isa<Var>(Node)) {
      return Node.accept(*this);
    }
    if (llvm::isa<Bool>(Node)) {
      return Node.accept(*this);
    }
    if (llvm::isa<If>(Node)) {
      return Node.accept(*this);
    }
    if (llvm::isa<Void>(Node)) {
      return Node.accept(*this);
    }
    if (llvm::isa<Begin>(Node)) {
      return Node.accept(*this);
    }
    HasStupidError = true;
    return SemaInfo(TypeUndefined);
  }

  virtual SemaInfo visit(Prim &Node) override {
    auto &PrimNode = llvm::cast<Prim>(Node);
    if (PrimNode.getOp() == tok::read) {
      return SemaInfo(TypeInt | TypeBool);
    }
    if (PrimNode.getE1() and !PrimNode.getE2()) {
      SemaInfo::NodeType expectedType = TypeUndefined;
      SemaInfo::NodeType returnType = TypeUndefined;
      if (PrimNode.getOp() == tok::minus) {
        expectedType = TypeInt;
        returnType = TypeInt;
      }
      if (PrimNode.getOp() == tok::log_not) {
        expectedType = TypeBool;
        returnType = TypeBool;
      }
      if (PrimNode.getOp() == tok::kw_set) {
        expectedType = ~TypeUndefined;
        returnType = TypeVoid;
      }
      const SemaInfo &S = PrimNode.getE1()->accept(*this);
      if (!S.matchType(expectedType)) {
        return SemaInfo(ErrorTypeMismatch);
      }
      return SemaInfo(returnType);
    }
    if (PrimNode.getOp() == tok::cmp_equal) {
      const SemaInfo &S1 = PrimNode.getE1()->accept(*this);
      const SemaInfo &S2 = PrimNode.getE2()->accept(*this);

      if (!S1.matchType(S2.getType())) {
        return SemaInfo(ErrorTypeMismatch);
      }
      return SemaInfo(TypeBool);
    }
    if (PrimNode.getOp() == tok::log_and || PrimNode.getOp() == tok::log_or) {
      const SemaInfo &S1 = PrimNode.getE1()->accept(*this);
      const SemaInfo &S2 = PrimNode.getE2()->accept(*this);

      if (!S1.matchType(TypeBool) || !S2.matchType(TypeBool)) {
        return SemaInfo(ErrorTypeMismatch);
      }
      return SemaInfo(TypeBool);
    }
    if (PrimNode.getOp() == tok::kw_let) {
      const SemaInfo &Svar = PrimNode.getE1()->accept(*this);
      const SemaInfo &Sbody = PrimNode.getE2()->accept(*this);

      if (!Svar.matchType(~TypeUndefined)) {
        return SemaInfo(ErrorTypeMismatch);
      }

      return SemaInfo(Sbody.getType());
    }
    if (PrimNode.getOp() == tok::kw_loop_while) {
      const SemaInfo &Scond = PrimNode.getE1()->accept(*this);
      const SemaInfo &Sbody = PrimNode.getE2()->accept(*this);

      if (!Scond.matchType(TypeBool) || !Sbody.matchType(~TypeUndefined)) {
        return SemaInfo(ErrorTypeMismatch);
      }

      return SemaInfo(TypeVoid);
    }
    SemaInfo::NodeType returnType = TypeUndefined;
    if (PrimNode.getOp() == tok::plus || PrimNode.getOp() == tok::minus) {
      returnType = TypeInt;
    }
    if (PrimNode.getOp() == tok::cmp_gt || PrimNode.getOp() == tok::cmp_gte || PrimNode.getOp() == tok::cmp_lt || PrimNode.getOp() == tok::cmp_lte) {
      returnType = TypeBool;
    }
    const SemaInfo &S1 = PrimNode.getE1()->accept(*this);
    const SemaInfo &S2 = PrimNode.getE2()->accept(*this);
    if (!S1.matchType(TypeInt) || !S2.matchType(TypeInt) || returnType == TypeUndefined) {
      return SemaInfo(ErrorTypeMismatch);
    }
    return SemaInfo(returnType);
  }

  virtual SemaInfo visit(Int &Node) override { return SemaInfo(TypeInt); }
  virtual SemaInfo visit(Bool &Node) override { return SemaInfo(TypeBool); }
  virtual SemaInfo visit(Void &Node) override { return SemaInfo(TypeVoid); }

  virtual SemaInfo visit(Var &Node) override {
    auto &VarNode = llvm::cast<Var>(Node);
    
    if (VarNode.getValue()) {
      const SemaInfo &S = VarNode.getValue()->accept(*this);
      return SemaInfo(S.getType());
    }

    for (auto it = Context.rbegin(); it != Context.rend(); it++) {
      StringRef& temp = (*it).first;
      if (temp == VarNode.getName()) {
        return SemaInfo((*it).second);
      }
    }

    return SemaInfo(ErrorUndefinedVar);
  }

  virtual SemaInfo visit(If &Node) override {
    const SemaInfo &S1 = Node.getE1()->accept(*this);
    if (!S1.matchType(TypeBool)) {
      return SemaInfo(ErrorTypeMismatch);
    }

    const SemaInfo &S2 = Node.getE2()->accept(*this);
    const SemaInfo &S3 = Node.getE3()->accept(*this);

    if (S2.getType() != S3.getType()) {
      return SemaInfo(ErrorBranchTypeMismatch);
    }

    return SemaInfo(S2.getType());
  }

  virtual SemaInfo visit(Begin &Node) override {
    const std::vector<Expr*> &exprs = Node.getExprs();
    for (auto expr : exprs) {
      const SemaInfo &S = expr->accept(*this);
      if (S.matchType(TypeUndefined)) {
        return SemaInfo(ErrorTypeMismatch);
      }
    }

    const SemaInfo &S = Node.getLast()->accept(*this);

    return SemaInfo(S.getType());
  }
};
} // namespace

bool Sema::semantic(AST *Tree) {
  if (!Tree)
    return false;
  ProgramCheck Check;
  const SemaInfo &S = Tree->accept(Check);
  if (S.matchType(SemaInfo::NodeType::TypeUndefined) || S.getError() != SemaInfo::ErrorCode::ErrorNone)
    return false;
  return !Check.hasError();
}
