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
template <typename Tag, typename T> class Literal;
class Expr;
template <typename Tag, typename... Types> class Prim;
class Var;
class Vector;

class SemaInfo;

template <typename T>
class ASTVisitor {
public:
  virtual ~ASTVisitor() {}
  virtual T visit(Program &) = 0;
  virtual T visit(Literal &) = 0;
  virtual T visit(Prim &) = 0;
  virtual T visit(Var &) = 0;
  virtual T visit(Vector &) = 0;
};

template <const char* Name>
struct StringTag {
    static constexpr const char* value = Name;
};

template <typename Tag>
struct LiteralTraits;

template <typename Tag>
struct PrimTraits;

template <typename Tuple1, typename Tuple2> struct is_same_tuple : std::false_type {};

template <typename... T1s, typename... T2s>
struct is_same_tuple<std::tuple<T1s...>, std::tuple<T2s...>>
  : std::bool_constant<(std::is_same_v<T1s, T2s> && ...)> {};

#define DEFINE_LITERAL_TRAITS(TAG, TYPE)                                                                    \
    inline constexpr char LiteralName##TAG[] = "Literal" #TAG;                                              \
    struct LiteralTag##TAG : StringTag<LiteralName##TAG> {};                                                \
    template <>                                                                                             \
    struct LiteralTraits<LiteralTag##TAG> { using OperandTypes = TYPE; };

#define DEFINE_PRIM_TRAITS(ARITY, TAG, ...)                                                                 \
    inline constexpr char Prim##ARITY##OpName##TAG[] = "Prim" #TAG;                                         \
    struct Prim##ARITY##OpTag##TAG : StringTag<Prim##ARITY##OpName##TAG> {};                                \
    template <>                                                                                             \
    struct PrimTraits<Prim##ARITY##OpTag##TAG> { using OperandTypes = std::tuple<__VA_ARGS__>; };
    

DEFINE_LITERAL_TRAITS(Int, int)
DEFINE_LITERAL_TRAITS(Bool, bool)
DEFINE_LITERAL_TRAITS(Void, void)

DEFINE_PRIM_TRAITS(Nullary, Read)

DEFINE_PRIM_TRAITS(Unary, Set, Var*)
DEFINE_PRIM_TRAITS(Unary, Minus, AST*)
DEFINE_PRIM_TRAITS(Unary, LogNot, AST*)
DEFINE_PRIM_TRAITS(Unary, VarRef, StringRef)
DEFINE_PRIM_TRAITS(Unary, VecLen, Vector*)
DEFINE_PRIM_TRAITS(Unary, VecInit, std::vector<AST*>)

DEFINE_PRIM_TRAITS(Binary, Let, Var*, AST*)
DEFINE_PRIM_TRAITS(Binary, Plus, AST*, AST*)
DEFINE_PRIM_TRAITS(Binary, CmpLT, AST*, AST*)
DEFINE_PRIM_TRAITS(Binary, CmpGT, AST*, AST*)
DEFINE_PRIM_TRAITS(Binary, Begin, std::vector<AST*>, AST*)
DEFINE_PRIM_TRAITS(Binary, Equal, AST*, AST*)
DEFINE_PRIM_TRAITS(Binary, LogOr, AST*, AST*)
DEFINE_PRIM_TRAITS(Binary, Minus, AST*, AST*)
DEFINE_PRIM_TRAITS(Binary, While, AST*, AST*)
DEFINE_PRIM_TRAITS(Binary, CmpLTE, AST*, AST*)
DEFINE_PRIM_TRAITS(Binary, CmpGTE, AST*, AST*)
DEFINE_PRIM_TRAITS(Binary, LogAnd, AST*, AST*)
DEFINE_PRIM_TRAITS(Binary, VarDef, StringRef, AST*)
DEFINE_PRIM_TRAITS(Binary, VecRef, Vector*, Literal<LiteralTagInt, int>*)

DEFINE_PRIM_TRAITS(Ternary, VecSet, Vector*, Literal<LiteralTagInt, int>*, AST*)
DEFINE_PRIM_TRAITS(Ternary, If, AST*, AST*, AST*)

#undef DEFINE_LITERAL_TRAITS
#undef DEFINE_PRIM_TRAITS

class SemaInfo {
public:
  enum NodeType { TypeUndefined = 1ULL << 0, TypeBool = 1ULL << 1, TypeInt = 1ULL << 2, TypeVoid = 1ULL << 3, TypeVec = 1ULL << 4};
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
  Expr* vecPtr = NULL;
  inline bool matchType(NodeType Type) const { return Type & this->Type; }
  inline bool isValidType() const { return !matchType(~TypeUndefined); }

public:
  SemaInfo(NodeType Type) : Type(Type) {
    assert(Type != TypeVec);
  }

  SemaInfo(NodeType Type, Expr* vecPtr) : Type(Type), vecPtr(vecPtr) {
    assert(Type == TypeVec);
  }

  SemaInfo(SemaInfo *S) : Type(S->Type), vecPtr(S->vecPtr) {}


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
  Expr *getVecPtr() const { return vecPtr; }
};

class AST {
public:
  SemaInfo *typeInfo;
  std::string name;
  SemaInfo::NodeType getNodeType() const { return typeInfo->getType(); };
  enum NodeKind {
    NodeLiteral,
  };
  NodeKind nodekind;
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

template <typename Tag, typename T>
class Literal : public AST {
  using ExpectedType = LiteralTraits<Tag>::OperandTypes;
  using PassedType = std::tuple<T>;

  static_assert(is_same_tuple<ExpectedType, PassedType>, "Literal<T> is only allowed for int and bool");

private:
  T Value;
  Literal(T value) : AST(Tag::value), Value(value) {}

public:
  T getValue() const { return Value; }

  virtual SemaInfo* accept(ASTVisitor<SemaInfo*>& V) override {
    SemaInfo* S = V.visit(*this);
    return S;
  }

  virtual void accept(ASTVisitor<void>& V) override { V.visit(*this); }

  template <typename FriendType>
  friend Literal<Tag, FriendType> make_literal(FriendType value) {
    static_assert(is_valid_literal<FriendType>::value, "Invalid Literal type");
    return Literal<Tag, FriendType>(value);
  }
};

template <typename Tag>
class Literal<Tag, void> : public AST {
public:
    template <typename CheckType>
    struct is_valid_type : std::false_type {};
    
private:
    Literal() : AST(VoidLiteralTag::value) {}
public:
    void getValue() const { assert(false && "getValue() should not be called on Literal<void>"); }
  
    virtual SemaInfo* accept(ASTVisitor<SemaInfo*>& V) override {
        SemaInfo* S = V.visit(*this);
        return S;
    }
  
    virtual void accept(ASTVisitor<void>& V) override { V.visit(*this); }
  
    friend Literal<Tag, void> make_literal() {
        return Literal<Tag, void>();
    }
};
  
template <typename Tag, typename... Types>
class Prim : public AST {
  using ExpectedTypes = typename PrimTraits<Tag>::OperandTypes;
  using PassedTypes = std::tuple<Types...>;

  static_assert(is_same_tuple<ExpectedTypes, PassedTypes>, "Prim<Types...> instantiated with invalid type combination.");

private:
  TokenKind Op;
  std::tuple<Types...> params;
  Prim(TokenKind op, Types... args) : AST(Tag::value), Op(op), params(std::make_tuple(args...)) {}

public:
  template <typename... T>
  struct is_valid_prim_type : std::false_type {};

  template <std::size_t N>
  auto getParam() const {
    return std::get<N>(params);
  }

  template <typename TagParam = Tag, typename... FriendTypes>
  friend Prim<TagParam, FriendTypes...> make_prim(TokenKind op, FriendTypes... args) {
    static_assert(Prim<TagParam, FriendTypes...>::template is_valid_prim_type<FriendTypes...>::value, "Invalid Prim type combination");
    return Prim<TagParam, FriendTypes...>(op, args...);
  }
};

#endif