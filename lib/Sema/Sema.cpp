#include "llracket/Sema/Sema.h"
#include "llvm/ADT/StringSet.h"
#include "llvm/Support/raw_ostream.h"
#include <vector>
#include <deque>
#include <iostream>

namespace {
class ProgramCheck : public ASTVisitor<SemaInfo*> {
  std::deque<std::string> callstack;
  std::vector<std::pair<StringRef, SemaInfo*>> Context;

public:
  using enum SemaInfo::NodeType;
  enum ErrorCode { ErrorNone, ErrorTypeMismatch, ErrorUndefinedVar, ErrorBranchTypeMismatch, ErrorAmbiguousType, ErrorUnexpectedASTNode, EnumErrorCount };
  std::string errorString[EnumErrorCount] = {
    "ErrorNone",
    "ErrorTypeMismatch",
    "ErrorUndefinedVar",
    "ErrorBranchTypeMismatch",
    "ErrorAmbiguousType",
    "ErrorUnexpectedASTNode",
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

  SemaInfo *visitNode(AST &node) {
    callstack.push_back(node.name);
    SemaInfo *S = node.accept(*this);
    callstack.pop_back();
    return S;
  }

  SemaInfo *visitNode(AST *node) {
    return visitNode(*node);
  }

  // #undef visitNode
  // #define visitNode(param) (std::cerr << "Calling FunctionName from " << __FUNCTION__ << ":" << __LINE__ << std::endl, visitNodeTemp(param))

  void ensureOrRaise(SemaInfo *S, SemaInfo::NodeType t) {
    if (!S->ensureType(t)) {
      raiseError(ErrorTypeMismatch);
    }
  }

  void ensureOrRaise(SemaInfo *S1, SemaInfo *S2, bool allowAmbiguity = false) {
    if (!SemaInfo::mutuallyEnsureType(S1, S2, allowAmbiguity)) {
      raiseError(ErrorBranchTypeMismatch);
    }
  }

  void equalOrRaise(Expr::ExprKind A, Expr::ExprKind B) {
    if (A != B) {
      raiseError(ErrorTypeMismatch);
    }
  }

  void ifAmbigRaise(SemaInfo *S) {
    if (S->isAmbiguousType()) {
      raiseError(ErrorAmbiguousType);
    }
  }

  void ifUndefRaise(SemaInfo *S) {
    if (!S->ensureType(~TypeUndefined)) {
      raiseError(ErrorTypeMismatch);
    }
  }

  virtual SemaInfo *visit(Program &Node) override {
    if (llvm::isa<Program>(Node)) {
      SemaInfo *S = visitNode(Node.getExpr());
      ifAmbigRaise(S);
      ifUndefRaise(S);
      return S;
    }
    raiseError(ErrorUnexpectedASTNode);
  }

  virtual SemaInfo *visit(Expr &Node) override {
    if (llvm::isa<Prim, Int, Var, Bool, If, Void, Begin>(Node)) {
      return visitNode(Node);
    }
    raiseError(ErrorUnexpectedASTNode);
  }

  virtual SemaInfo *visit(Prim &Node) override {
    auto &PrimNode = llvm::cast<Prim>(Node);
    
    // Read
    if (PrimNode.getOp() == tok::read) {
      if (callstack.size() >= 3) {
        callstack.pop_back();
        if (callstack.back() == "Var") {
          callstack.pop_back();
          if (callstack.back() == "Prim-Let") {
            callstack.push_back("Var");
            callstack.push_back("Prim");
            return new SemaInfo(TypeInt);
          }
          callstack.push_back("Var");
        }
        else {
          callstack.push_back("Prim");
        }
      }
      return new SemaInfo(TypeInt | TypeBool);
    }

    // Minus, Logical Not, Set
    if (PrimNode.getE1() && !PrimNode.getE2()) {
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
      if (PrimNode.getOp() == tok::kw_vec_len) {
        expectedType = TypeVec;
        returnType = TypeInt;
      }
      ensureOrRaise(visitNode(PrimNode.getE1()), expectedType);
      return new SemaInfo(returnType);
    }

    // Vector Ref
    if (PrimNode.getOp() == tok::kw_vec_ref) {
      SemaInfo *S1 = visitNode(Node.getE1());
      ensureOrRaise(S1, TypeVec);

      SemaInfo *S2 = visitNode(Node.getE2());
      ensureOrRaise(S2, TypeInt);
      equalOrRaise(Node.getE2()->getKind(), Expr::ExprInt);

      int index;
      static_cast<Int*>(Node.getE2())->getValue().getAsInteger(10, index);

      SemaInfo::NodeType Ret = static_cast<Begin*>(Node.getE1())->getExprs()[index]->getNodeType();

      return new SemaInfo(Ret);
    }

    // Vector Set
    if (PrimNode.getOp() == tok::kw_vec_set) {
      SemaInfo *S1 = visitNode(Node.getE1());
      ensureOrRaise(S1, TypeVec);

      SemaInfo *S2 = visitNode(Node.getE2());
      ensureOrRaise(S2, TypeInt);
      equalOrRaise(Node.getE2()->getKind(), Expr::ExprInt);

      int index;
      static_cast<Int*>(Node.getE2())->getValue().getAsInteger(10, index);
      SemaInfo::NodeType Check = static_cast<Begin*>(Node.getE1())->getExprs()[index]->getNodeType();

      SemaInfo *S3 = visitNode(Node.getE3());
      ensureOrRaise(S3, Check);

      return new SemaInfo(TypeVoid);
    }

    // If
    if (PrimNode.getOp() == tok::kw_cond_if) {
      SemaInfo *S1 = visitNode(Node.getE1());
      ensureOrRaise(S1, TypeBool);

      SemaInfo *S2 = visitNode(Node.getE2());
      SemaInfo *S3 = visitNode(Node.getE3());
      ensureOrRaise(S2, S3, true);

      // We do this to allow ambiguous if's to be resolved later.
      // For example (+ (if (eq? 3 4) (read) (read)) 5) can only
      // be resolved when we return to the '+' AST node.
      Node.getE3()->typeInfo = S2;
      return new SemaInfo(S2->getType());
    }

    // Equal
    if (PrimNode.getOp() == tok::cmp_equal) {
      SemaInfo *S1 = visitNode(PrimNode.getE1());
      SemaInfo *S2 = visitNode(PrimNode.getE2());

      ensureOrRaise(S1, S2);
      ifAmbigRaise(S1);
      return new SemaInfo(TypeBool);
    }

    // Logical And, Logical Or
    if ((PrimNode.getOp() == tok::log_and) || (PrimNode.getOp() == tok::log_or)) {
      SemaInfo *S1 = visitNode(PrimNode.getE1());
      SemaInfo *S2 = visitNode(PrimNode.getE2());

      ensureOrRaise(S1, TypeBool);
      ensureOrRaise(S2, TypeBool);
      return new SemaInfo(TypeBool);
    }

    // Let
    if (PrimNode.getOp() == tok::kw_let) {
      SemaInfo *Svar = visitNode(PrimNode.getE1());
      SemaInfo *Sbody = visitNode(PrimNode.getE2());

      ifAmbigRaise(Svar);
      return Sbody;
    }

    // While
    if (PrimNode.getOp() == tok::kw_loop_while) {
      SemaInfo *Scond = visitNode(PrimNode.getE1());
      SemaInfo *Sbody = visitNode(PrimNode.getE2());

      ensureOrRaise(Scond, TypeBool);
      ifAmbigRaise(Sbody);
      return new SemaInfo(TypeVoid);
    }

    // Plus, Minus, <, <=, >, >=
    SemaInfo::NodeType returnType = TypeUndefined;
    if (PrimNode.getOp() == tok::plus || PrimNode.getOp() == tok::minus) {
      returnType = TypeInt;
    } else if (PrimNode.getOp() == tok::cmp_gt || PrimNode.getOp() == tok::cmp_gte || PrimNode.getOp() == tok::cmp_lt || PrimNode.getOp() == tok::cmp_lte) {
      returnType = TypeBool;
    } else {
      raiseError(ErrorUnexpectedASTNode);
    }

    SemaInfo *S1 = visitNode(PrimNode.getE1());
    SemaInfo *S2 = visitNode(PrimNode.getE2());
    ensureOrRaise(S1, TypeInt);
    ensureOrRaise(S2, TypeInt);
    return new SemaInfo(returnType);
  }

  virtual SemaInfo *visit(Int &Node) override { return new SemaInfo(TypeInt); }
  virtual SemaInfo *visit(Bool &Node) override { return new SemaInfo(TypeBool); }
  virtual SemaInfo *visit(Void &Node) override { return new SemaInfo(TypeVoid); }

  virtual SemaInfo *visit(Var &Node) override {
    if (Node.getValue()) {
      SemaInfo *S = visitNode(Node.getValue());
      ifAmbigRaise(S);
      Context.push_back({Node.getName(), S});
      return new SemaInfo(S->getType());
    }

    for (auto it = Context.rbegin(); it != Context.rend(); it++) {
      StringRef& temp = (*it).first;
      if (temp == Node.getName()) {
        return new SemaInfo((*it).second->getType());
      }
    }

    raiseError(ErrorUndefinedVar);
  }

  virtual SemaInfo *visit(Begin &Node) override {
    const std::vector<Expr*> &exprs = Node.getExprs();
    for (auto expr : exprs) {
      ifAmbigRaise(visitNode(expr));
    }

    if (Node.getLast() == NULL) {
      return new SemaInfo(TypeVec);
    }

    SemaInfo *S = visitNode(Node.getLast());
    return S;
  }
};
} // namespace

bool Sema::semantic(AST *Tree) {
  if (!Tree)
    return false;
  ProgramCheck Check;
  Tree->accept(Check);
  return true;
}
