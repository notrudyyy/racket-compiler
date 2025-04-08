#ifndef LLRACKET_AST_AST_H
#define LLRACKET_AST_AST_H

#include "llracket/Lexer/Token.h"
#include <any>
#include <bit>
#include <llvm/ADT/StringMap.h>
#include <llvm/ADT/StringRef.h>
#include <vector>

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
  enum NodeType { TypeUndefined = 1ULL << 0, TypeBool = 1ULL << 1, TypeInt = 1ULL << 2, TypeVoid = 1ULL << 3};
  friend inline NodeType operator|(const NodeType &a, const NodeType &b) {
    return static_cast<NodeType>(static_cast<int>(a) | static_cast<int>(b));
  };
  friend inline NodeType operator&(const NodeType &a, const NodeType &b) {
    return static_cast<NodeType>(static_cast<int>(a) & static_cast<int>(b));
  };
  friend inline NodeType operator~(const NodeType &a) {
    return static_cast<NodeType>(~static_cast<int>(a));
  };

  inline bool operator==(const SemaInfo &S) {
    return this->Type == S.Type;
  }

private:
  NodeType Type;
  inline bool matchType(NodeType Type) const { return Type & this->Type; }
  inline bool isValidType() const { return !matchType(~TypeUndefined); }

public:
  SemaInfo(NodeType Type) : Type(Type) {}


  bool ensureType(NodeType Type) {
    if (!this->matchType(Type)) {
      return false;
    }
    this->Type = this->Type & Type;
    return true;
  }

  static bool mutuallyEnsureType(SemaInfo* S1, SemaInfo* S2, bool allowAmbiguity = false) {
    if ((!allowAmbiguity && (S1->isAmbiguousType() && S2->isAmbiguousType())) || !S1->matchType(S2->Type)) {
      return false;
    }
  
    NodeType mutual = S1->Type & S2->Type;
    S1->Type = mutual;
    S2->Type = mutual;
    return true;
  }

  inline bool isAmbiguousType() const { return std::popcount(static_cast<std::uint64_t>(this->Type)) != 1; }

  NodeType getType() const { return Type; }
};

class AST {
public:
  SemaInfo *typeInfo;
  std::string name;
  SemaInfo::NodeType getNodeType() const { return typeInfo->getType(); };
  AST(const std::string &name) : name(name) {}
  virtual ~AST() {}
  virtual SemaInfo *accept(ASTVisitor<SemaInfo*> &V) = 0;
  virtual void accept(ASTVisitor<void> &V) = 0;
};

class Program : public AST {
  Expr *E;
  ProgramInfo Info;

public:
  Program(Expr *E) : Program(E, ProgramInfo()) {};
  Program(Expr *E, ProgramInfo Info) : AST("Program"), E(E), Info(Info) {};

  Expr *getExpr() const { return E; };
  ProgramInfo getInfo() const { return Info; };

  virtual SemaInfo *accept(ASTVisitor<SemaInfo*> &V) override {
    SemaInfo *S = V.visit(*this);
    this->typeInfo = S;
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
  Expr(ExprKind Kind, const std::string exprname="Expr") : AST(exprname), Kind(Kind) {}

  ExprKind getKind() const { return Kind; }
  virtual SemaInfo *accept(ASTVisitor<SemaInfo*> &V) override {
    SemaInfo *S = V.visit(*this);
    this->typeInfo = S;
    return S;
  }
  virtual void accept(ASTVisitor<void> &V) override { V.visit(*this); };
};

class Var : public Expr {
  StringRef Name;
  Expr *Value = NULL;

public:
  Var(StringRef Name) : Var(Name, NULL) {};
  Var(StringRef Name, Expr *Value) : Expr(ExprVar, "Var"), Name(Name), Value(Value) {};
  
  StringRef getName() const { return Name; };
  Expr *getValue() const { return Value; };
  virtual SemaInfo *accept(ASTVisitor<SemaInfo*> &V) override {
    SemaInfo *S = V.visit(*this);
    this->typeInfo = S;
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
  Prim(TokenKind Op) : Prim(Op, NULL, NULL) {};
  Prim(TokenKind Op, Expr *E1) : Prim(Op, E1, NULL) {};
  Prim(TokenKind Op, StringRef VarName, Expr *EVar) : Prim(Op, new Var(VarName, EVar), NULL) {};
  Prim(TokenKind Op, StringRef VarName, Expr *EVar, Expr *EBody) : Prim(Op, new Var(VarName, EVar), EBody) {};
  Prim(TokenKind Op, Expr *E1, Expr *E2)
      : Expr(ExprPrim, "Prim"), Op(Op), E1(E1), E2(E2) {
        switch (Op)
        {
        case TokenKind::kw_let:
          name.append("-Let");
          break;
        default:
          break;
        }
      };

  TokenKind getOp() const { return Op; };
  Expr *getE1() const { return E1; };
  Expr *getE2() const { return E2; };
  virtual SemaInfo *accept(ASTVisitor<SemaInfo*> &V) override {
    SemaInfo *S = V.visit(*this);
    this->typeInfo = S;
    return S;
  }
  virtual void accept(ASTVisitor<void> &V) override { V.visit(*this); };

  static bool classof(const Expr *E) { return E->getKind() == ExprPrim; }
};

class Int : public Expr {
  StringRef Value;

public:
  Int(StringRef Value) : Expr(ExprInt, "Int"), Value(Value) {};
  StringRef getValue() const { return Value; };
  virtual SemaInfo *accept(ASTVisitor<SemaInfo*> &V) override {
    SemaInfo *S = V.visit(*this);
    this->typeInfo = S;
    return S;
  }
  virtual void accept(ASTVisitor<void> &V) override { V.visit(*this); };

  static bool classof(const Expr *E) { return true; }
};

class Bool : public Expr {
  bool Value;

public:
  Bool(StringRef Value) : Expr(ExprInt, "Bool"), Value(Value == "#t") {};
  bool getValue() const { return Value; };
  virtual SemaInfo *accept(ASTVisitor<SemaInfo*> &V) override {
    SemaInfo *S = V.visit(*this);
    this->typeInfo = S;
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
      : Expr(ExprIf, "If"), E1(E1), E2(E2), E3(E3) {};

  Expr *getE1() const { return E1; };
  Expr *getE2() const { return E2; };
  Expr *getE3() const { return E3; };
  virtual SemaInfo *accept(ASTVisitor<SemaInfo*> &V) override {
    SemaInfo *S = V.visit(*this);
    this->typeInfo = S;
    return S;
  }
  virtual void accept(ASTVisitor<void> &V) override { V.visit(*this); };

  static bool classof(const Expr *E) { return E->getKind() == ExprPrim; }
};
class Begin : public Expr {
  std::vector<Expr*> exprs;
  Expr *last;

public:
  Begin(std::vector<Expr*> exprs, Expr *last) : Expr(ExprBegin, "Begin"), exprs(exprs), last(last) {};

  std::vector<Expr*> getExprs() const { return exprs; };
  Expr* getLast() const { return last; };
  virtual SemaInfo *accept(ASTVisitor<SemaInfo*> &V) override {
    SemaInfo *S = V.visit(*this);
    this->typeInfo = S;
    return S;
  }
  virtual void accept(ASTVisitor<void> &V) override { V.visit(*this); };

  static bool classof(const Expr *E) { return E->getKind() == ExprBegin; }
};

class Void : public Expr {
public:
  Void() : Expr(ExprVoid, "Void") {};
  virtual SemaInfo *accept(ASTVisitor<SemaInfo*> &V) override {
    SemaInfo *S = V.visit(*this);
    this->typeInfo = S;
    return S;
  }
  virtual void accept(ASTVisitor<void> &V) override { V.visit(*this); };

  static bool classof(const Expr *E) { return true; }
};

#endif
