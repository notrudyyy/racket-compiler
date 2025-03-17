#include "llracket/Sema/Sema.h"
#include "llvm/ADT/StringSet.h"
#include "llvm/Support/raw_ostream.h"
#include <vector>

namespace {
class ProgramCheck : public ASTVisitor {
  std::vector<StringRef> Context;
  bool HasError;

public:
  ProgramCheck() : HasError(false) {}

  bool hasError() { return HasError; }

  virtual void visit(Program &Node) override {
    if (Node.getExpr())
      Node.getExpr()->accept(*this);
    else
      HasError = true;
  };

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
    HasError = true;
  }

  virtual void visit(Prim &Node) override {
    auto &PrimNode = llvm::cast<Prim>(Node);
    if (PrimNode.getOp() == tok::read) {
      return;
    }
    if (PrimNode.getOp() == tok::minus || PrimNode.getOp() == tok::log_not) {
      if (PrimNode.getE1() and !PrimNode.getE2()) {
        PrimNode.getE1()->accept(*this);
        return;
      }
    }
    if (PrimNode.getOp() == tok::plus || PrimNode.getOp() == tok::minus || PrimNode.getOp() == tok::cmp_gt || PrimNode.getOp() == tok::cmp_gte || PrimNode.getOp() == tok::cmp_equal || PrimNode.getOp() == tok::cmp_lt || PrimNode.getOp() == tok::cmp_lte) {
      PrimNode.getE1()->accept(*this);
      PrimNode.getE2()->accept(*this);
      return;
    }
    HasError = true;
  }

  virtual void visit(Int &Node) override { return; }
  virtual void visit(Bool &Node) override { return; }

  virtual void visit(Var &Node) override {
    auto &VarNode = llvm::cast<Var>(Node);
    
    if (VarNode.getValue()) {
      VarNode.getValue()->accept(*this);
      return;
    }

    for (auto it = Context.rbegin(); it != Context.rend(); it++) {
      StringRef& temp = *it;
      if (temp == VarNode.getName())
        return;
    }

    HasError = true;
    return;
  }

  virtual void visit(Let &Node) override {
    auto &LetNode = llvm::cast<Let>(Node);
    
    const auto &Var = LetNode.getVar();
    Var->getValue()->accept(*this);
    
    Context.push_back(Var->getName());
    LetNode.getEBody()->accept(*this);
    Context.pop_back();
    
    return;
  }

  virtual void visit(If &Node) override {
    Node.getE1()->accept(*this);
    Node.getE2()->accept(*this);
    Node.getE3()->accept(*this);
    return;
  }
};
} // namespace

bool Sema::semantic(AST *Tree) {
  if (!Tree)
    return false;
  ProgramCheck Check;
  Tree->accept(Check);
  return !Check.hasError();
}
