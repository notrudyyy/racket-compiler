#ifndef LLRACKET_AST_AST_H
#define LLRACKET_AST_AST_H

#include "llracket/Lexer/Token.h"
#include <any>
#include <llvm/ADT/StringMap.h>
#include <llvm/ADT/StringRef.h>

class AST;
class Program;
typedef llvm::StringMap<std::any> ProgramInfo;
class Expr;
class Prim;
class Int;
class Var;
class Bool;
class If;
class Begin;
class Void;

class SemaInfo;

template <typename T>
class ASTVisitor {
public:
  virtual ~ASTVisitor() {}
  virtual T visit(Program &) = 0;
  virtual T visit(Expr &) = 0;
  virtual T visit(Prim &) = 0;
  virtual T visit(Int &) = 0;
  virtual T visit(Var &) = 0;
  virtual T visit(Bool &) = 0;
  virtual T visit(If &) = 0;
  virtual T visit(Begin &) = 0;
  virtual T visit(Void &) = 0;
};

class SemaInfo {
public:
  enum NodeType { TypeUndefined = 1 << 0, TypeBool = 1 << 1, TypeInt = 1 << 2, TypeVoid = 1 << 3};
  friend inline NodeType operator|(NodeType a, NodeType b) {
    return static_cast<NodeType>(static_cast<int>(a) | static_cast<int>(b));
  };
  friend inline NodeType operator&(NodeType a, NodeType b) {
    return static_cast<NodeType>(static_cast<int>(a) & static_cast<int>(b));
  };
  friend inline NodeType operator~(NodeType a) {
    return static_cast<NodeType>(~static_cast<int>(a));
  };
  enum ErrorCode { ErrorNone, ErrorTypeMismatch, ErrorUndefinedVar, ErrorBranchTypeMismatch };

private:
  const NodeType Type;
  const ErrorCode Error;

public:
  SemaInfo(NodeType Type) : Type(Type), Error(ErrorNone) {}
  SemaInfo(ErrorCode Error) : Type(TypeUndefined), Error(Error) {}

  bool matchType(NodeType Type) const { return Type & this->Type; }

  NodeType getType() const { return Type; }
  ErrorCode getError() const { return Error; }
};

class AST {
public:
  SemaInfo::NodeType nodeType;
  SemaInfo::NodeType getNodeType() const { return nodeType; };
  virtual ~AST() {}
  virtual SemaInfo accept(ASTVisitor<SemaInfo> &V) = 0;
  virtual void accept(ASTVisitor<void> &V) = 0;
};

class Program : public AST {
  Expr *E;
  ProgramInfo Info;

public:
  Program(Expr *E) : E(E) {};
  Program(Expr *E, ProgramInfo Info) : E(E), Info(Info) {};

  Expr *getExpr() const { return E; };
  ProgramInfo getInfo() const { return Info; };

  virtual SemaInfo accept(ASTVisitor<SemaInfo> &V) override {
    const SemaInfo &S = V.visit(*this);
    this->nodeType = S.getType();
    return S;
  }
  virtual void accept(ASTVisitor<void> &V) override { V.visit(*this); };
};

class Expr : public AST {
public:
  enum ExprKind { ExprPrim, ExprInt, ExprVar, ExprBool, ExprIf, ExprBegin, ExprVoid};

private:
  const ExprKind Kind;

public:
  Expr(ExprKind Kind) : Kind(Kind) {}

  ExprKind getKind() const { return Kind; }
  virtual SemaInfo accept(ASTVisitor<SemaInfo> &V) override {
    const SemaInfo &S = V.visit(*this);
    this->nodeType = S.getType();
    return S;
  }
  virtual void accept(ASTVisitor<void> &V) override { V.visit(*this); };
};

class Var : public Expr {
  StringRef Name;
  Expr *Value = NULL;

public:
  Var(StringRef Name) : Expr(ExprVar), Name(Name) {};
  Var(StringRef Name, Expr *Value) : Expr(ExprVar), Name(Name), Value(Value) {};
  
  StringRef getName() const { return Name; };
  Expr *getValue() const { return Value; };
  virtual SemaInfo accept(ASTVisitor<SemaInfo> &V) override {
    const SemaInfo &S = V.visit(*this);
    this->nodeType = S.getType();
    return S;
  }
  virtual void accept(ASTVisitor<void> &V) override { V.visit(*this); };

  static bool classof(const Expr *E) { return true; }
};

class Prim : public Expr {
  TokenKind Op;
  Expr *E1 = NULL;
  Expr *E2 = NULL;

public:
  Prim(TokenKind Op) : Expr(ExprPrim), Op(Op) {};
  Prim(TokenKind Op, Expr *E1) : Expr(ExprPrim), Op(Op), E1(E1) {};
  Prim(TokenKind Op, Expr *E1, Expr *E2)
      : Expr(ExprPrim), Op(Op), E1(E1), E2(E2) {};
  Prim(TokenKind Op, StringRef VarName, Expr *EVar) : Expr(ExprPrim), Op(Op), E1(new Var(VarName, EVar)) {};
  Prim(TokenKind Op, StringRef VarName, Expr *EVar, Expr *EBody) : Expr(ExprPrim), Op(Op), E1(new Var(VarName, EVar)), E2(EBody) {};

  TokenKind getOp() const { return Op; };
  Expr *getE1() const { return E1; };
  Expr *getE2() const { return E2; };
  virtual SemaInfo accept(ASTVisitor<SemaInfo> &V) override {
    const SemaInfo &S = V.visit(*this);
    this->nodeType = S.getType();
    return S;
  }
  virtual void accept(ASTVisitor<void> &V) override { V.visit(*this); };

  static bool classof(const Expr *E) { return E->getKind() == ExprPrim; }
};

class Int : public Expr {
  StringRef Value;

public:
  Int(StringRef Value) : Expr(ExprInt), Value(Value) {};
  StringRef getValue() const { return Value; };
  virtual SemaInfo accept(ASTVisitor<SemaInfo> &V) override {
    const SemaInfo &S = V.visit(*this);
    this->nodeType = S.getType();
    return S;
  }
  virtual void accept(ASTVisitor<void> &V) override { V.visit(*this); };

  static bool classof(const Expr *E) { return true; }
};

class Bool : public Expr {
  bool Value;

public:
  Bool(StringRef Value) : Expr(ExprInt), Value(Value == "#t") {};
  bool getValue() const { return Value; };
  virtual SemaInfo accept(ASTVisitor<SemaInfo> &V) override {
    const SemaInfo &S = V.visit(*this);
    this->nodeType = S.getType();
    return S;
  }
  virtual void accept(ASTVisitor<void> &V) override { V.visit(*this); };

  static bool classof(const Expr *E) { return true; }
};

class If : public Expr {
  Expr *E1 = NULL;
  Expr *E2 = NULL;
  Expr *E3 = NULL;

public:
  If(Expr *E1, Expr *E2, Expr *E3)
      : Expr(ExprIf), E1(E1), E2(E2), E3(E3) {};

  Expr *getE1() const { return E1; };
  Expr *getE2() const { return E2; };
  Expr *getE3() const { return E3; };
  virtual SemaInfo accept(ASTVisitor<SemaInfo> &V) override {
    const SemaInfo &S = V.visit(*this);
    this->nodeType = S.getType();
    return S;
  }
  virtual void accept(ASTVisitor<void> &V) override { V.visit(*this); };

  static bool classof(const Expr *E) { return E->getKind() == ExprPrim; }
};
class Begin : public Expr {
  std::vector<Expr*> exprs;
  Expr *last;

public:
  Begin(std::vector<Expr*> exprs, Expr *last) : Expr(ExprBegin), exprs(exprs), last(last) {};

  std::vector<Expr*> getExprs() const { return exprs; };
  Expr* getLast() const { return last; };
  virtual SemaInfo accept(ASTVisitor<SemaInfo> &V) override {
    const SemaInfo &S = V.visit(*this);
    this->nodeType = S.getType();
    return S;
  }
  virtual void accept(ASTVisitor<void> &V) override { V.visit(*this); };

  static bool classof(const Expr *E) { return E->getKind() == ExprBegin; }
};

class Void : public Expr {
public:
  Void() : Expr(ExprVoid) {};
  virtual SemaInfo accept(ASTVisitor<SemaInfo> &V) override {
    const SemaInfo &S = V.visit(*this);
    this->nodeType = S.getType();
    return S;
  }
  virtual void accept(ASTVisitor<void> &V) override { V.visit(*this); };

  static bool classof(const Expr *E) { return true; }
};

#endif
