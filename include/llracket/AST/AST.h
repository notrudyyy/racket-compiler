#ifndef LLRACKET_AST_AST_H
#define LLRACKET_AST_AST_H

#include "llracket/Lexer/Token.h"
#include <any>
#include <bit>
#include <llvm/ADT/StringMap.h>
#include <llvm/ADT/StringRef.h>
#include <vector>
#include <map>
#include <tuple>
#include <cassert>
#include <cstdint>
#include <type_traits>

class AST;
class Program;
typedef llvm::StringMap<std::any> ProgramInfo;
template <typename Tag, typename T> class Literal;
template <typename Tag, typename... Types> class Prim;
class NodeType;

template <typename Derived, typename RetType = NodeType*>
class ASTVisitorCRTP {
public:
  RetType visit(Program &node) {
    return static_cast<Derived*>(this)->visitProgram(node);
  }

  template <typename Tag, typename T>
  RetType visit(Literal<Tag, T> &node) {
    return static_cast<Derived*>(this)->visitLiteral(node);
  }
  template <typename Tag, typename... Types>
  RetType visit(Prim<Tag, Types...> &node) {
    return static_cast<Derived*>(this)->visitPrim(node);
  }
};

enum class ASTKind {
  Program,
  // Literals
  LiteralInt,
  LiteralBool,
  LiteralVoid,
  LiteralVector,
  // Nullary Prims
  PrimNullaryRead,
  PrimNullaryTypeInt,
  PrimNullaryTypeBool,
  PrimNullaryTypeVoid,
  // Unary Prims
  PrimUnaryMinus,
  PrimUnaryLogNot,
  PrimUnaryVecLen,
  PrimUnaryVarRef,
  PrimUnaryTypeVec,
  // Binary Prims
  PrimBinaryVarDef,
  PrimBinaryLet,
  PrimBinarySet,
  PrimBinaryPlus,
  PrimBinaryCmpLT,
  PrimBinaryCmpGT,
  PrimBinaryBegin,
  PrimBinaryEqual,
  PrimBinaryLogOr,
  PrimBinaryMinus,
  PrimBinaryWhile,
  PrimBinaryCmpLTE,
  PrimBinaryCmpGTE,
  PrimBinaryLogAnd,
  PrimBinaryVecRef,
  PrimBinaryTypeFunc,
  PrimBinaryFuncRef,
  // Ternary Prims
  PrimTernaryVecSet,
  PrimTernaryIf,
  PrimTernaryFuncDef
};

class AST {
public:
  std::string name;
  NodeType *typeInfo;
  AST(const std::string &name) : name(name), typeInfo(nullptr) {}
  virtual ~AST() {}

  virtual ASTKind getKind() const = 0;

  template<typename Visitor>
  auto accept(Visitor &v) -> decltype(v.visit(*this)) {
    return v.visit(*this);
  }
};

template <const char* Name>
struct StringTag {
    static constexpr const char* value = Name;
};

template <typename Tag>
struct LiteralTraits;

template <typename Tag>
struct PrimTraits;

#define LITERAL_TAG_TO_ASTKIND(TAG) \
    template <> struct TagToASTKind<LiteralTag##TAG> { \
        static constexpr ASTKind value = ASTKind::Literal##TAG; \
    };

#define Nullary_PRIM_TAG_TO_ASTKIND(TAG) \
    template <> struct TagToASTKind<PrimNullaryOpTag##TAG> { \
        static constexpr ASTKind value = ASTKind::PrimNullary##TAG; \
    };

#define Unary_PRIM_TAG_TO_ASTKIND(TAG) \
    template <> struct TagToASTKind<PrimUnaryOpTag##TAG> { \
        static constexpr ASTKind value = ASTKind::PrimUnary##TAG; \
    };

#define Binary_PRIM_TAG_TO_ASTKIND(TAG) \
    template <> struct TagToASTKind<PrimBinaryOpTag##TAG> { \
        static constexpr ASTKind value = ASTKind::PrimBinary##TAG; \
    };

#define Ternary_PRIM_TAG_TO_ASTKIND(TAG) \
    template <> struct TagToASTKind<PrimTernaryOpTag##TAG> { \
        static constexpr ASTKind value = ASTKind::PrimTernary##TAG; \
    };

template <typename Tag>
struct TagToASTKind;

template <typename Tuple1, typename Tuple2> struct is_same_tuple : std::false_type {};

template <typename... T1s, typename... T2s>
struct is_same_tuple<std::tuple<T1s...>, std::tuple<T2s...>>
  : std::bool_constant<(std::is_same_v<T1s, T2s> && ...)> {};

#define DEFINE_LITERAL_TRAITS(TAG, TYPE)                                                                    \
    inline constexpr char LiteralName##TAG[] = "Literal" #TAG;                                              \
    struct LiteralTag##TAG : StringTag<LiteralName##TAG> {};                                                \
    template <>                                                                                             \
    struct LiteralTraits<LiteralTag##TAG> { using OperandType = TYPE; };                                    \
    using Literal##TAG = Literal<LiteralTag##TAG, LiteralTraits<LiteralTag##TAG>::OperandType>;             \
    LITERAL_TAG_TO_ASTKIND(TAG)

#define DEFINE_PRIM_TRAITS(ARITY, TAG, ...)                                                                 \
    inline constexpr char Prim##ARITY##OpName##TAG[] = "Prim" #TAG;                                         \
    struct Prim##ARITY##OpTag##TAG : StringTag<Prim##ARITY##OpName##TAG> {};                                \
    template <>                                                                                             \
    struct PrimTraits<Prim##ARITY##OpTag##TAG> { using OperandTypes = std::tuple<__VA_ARGS__>; };           \
    using Prim##ARITY##TAG = Prim<Prim##ARITY##OpTag##TAG, __VA_ARGS__>;                                    \
    ARITY##_PRIM_TAG_TO_ASTKIND(TAG)

/*
The Void literal is defined as an overloaded instance of Literal due to the inherent
limitation of the void type not being able to be a parameter to a function.
*/

DEFINE_LITERAL_TRAITS(Int, int)
DEFINE_LITERAL_TRAITS(Bool, bool)
DEFINE_LITERAL_TRAITS(Void, void)
DEFINE_LITERAL_TRAITS(Vector, std::vector<AST*>)

DEFINE_PRIM_TRAITS(Nullary, Read, void*)
DEFINE_PRIM_TRAITS(Nullary, TypeInt, void*)
DEFINE_PRIM_TRAITS(Nullary, TypeBool, void*)
DEFINE_PRIM_TRAITS(Nullary, TypeVoid, void*)

DEFINE_PRIM_TRAITS(Unary, Minus, AST*)
DEFINE_PRIM_TRAITS(Unary, LogNot, AST*)
DEFINE_PRIM_TRAITS(Unary, VecLen, AST*)
DEFINE_PRIM_TRAITS(Unary, VarRef, llvm::StringRef)
DEFINE_PRIM_TRAITS(Unary, TypeVec, std::vector<AST*>)

DEFINE_PRIM_TRAITS(Binary, VarDef, llvm::StringRef, AST*)
DEFINE_PRIM_TRAITS(Binary, Let, PrimBinaryVarDef*, AST*)
DEFINE_PRIM_TRAITS(Binary, Set, PrimUnaryVarRef*, AST*)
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
DEFINE_PRIM_TRAITS(Binary, VecRef, AST*, LiteralInt*)
DEFINE_PRIM_TRAITS(Binary, TypeFunc, std::vector<AST*>, AST*)
DEFINE_PRIM_TRAITS(Binary, FuncRef, llvm::StringRef, std::vector<AST*>)

DEFINE_PRIM_TRAITS(Ternary, VecSet, AST*, LiteralInt*, AST*)
DEFINE_PRIM_TRAITS(Ternary, If, AST*, AST*, AST*)
DEFINE_PRIM_TRAITS(Ternary, FuncDef, std::vector<PrimBinaryVarDef*>, PrimBinaryVarDef*, AST*)

#undef DEFINE_LITERAL_TRAITS
#undef DEFINE_PRIM_TRAITS

class NodeType {
private:
  using TypeOpFunction = bool (*)(NodeType*, NodeType*);

  /* These functions get swapped when the type changes. */
  TypeOpFunction swapabbleMatch;
  TypeOpFunction swapabbleEnsure;

public:
  /* Allowed Type Flags */
  enum TypeFlags { 
    TypeUndefined = 1ULL << 0,
    TypeBool = 1ULL << 1,
    TypeInt = 1ULL << 2,
    TypeVoid = 1ULL << 3,
    TypeVec = 1ULL << 4,
    TypeFunc = 1ULL << 5,
    TypeFlagsSize = 6,
  };
  friend inline TypeFlags operator|(const TypeFlags &a, const TypeFlags &b) {
    return static_cast<TypeFlags>(static_cast<std::uint64_t>(a) | static_cast<std::uint64_t>(b));
  };
  friend inline TypeFlags operator&(const TypeFlags &a, const TypeFlags &b) {
    return static_cast<TypeFlags>(static_cast<std::uint64_t>(a) & static_cast<std::uint64_t>(b));
  };
  friend inline TypeFlags operator~(const TypeFlags &a) {
    return static_cast<TypeFlags>(~static_cast<std::uint64_t>(a));
  };

  inline static bool isAmbiguous(TypeFlags &type) {
    return std::popcount(static_cast<std::uint64_t>(type)) != 1; 
  }

  inline static bool isAmbiguous(NodeType *nt) {
    return isAmbiguous(nt->type); 
  }

  /* Allowed Type Operations*/
  enum TypeOp { OpMatch, OpEnsure, TypeOpSize };

  bool match(NodeType *nt) { return this->swapabbleMatch(this, nt); };
  bool ensure(NodeType *nt) { return this->swapabbleEnsure(this, nt); };
private:
  /* The type of the node. */
  TypeFlags type;

  static bool OpMatchDefault(NodeType *a, NodeType *b) {
    return a->type & b->type;
  }

  static bool OpEnsureDefault(NodeType *a, NodeType *b) {
    if (!a->match(b)) {
      return false;
    }
    a->setType(a->type & b->type);
    return true;
  }

  /* Contains child node types. Only needed for TypeVec/TypeFunc. */
  std::vector<NodeType*> childTypes;

  /* Contains return type. Only needed for TypeFunc. */
  NodeType* retType;

  static bool OpMatchVec(NodeType *a, NodeType *b);
  static bool OpMatchFunc(NodeType *a, NodeType *b);

  /* Lookup table to swap class methods when type changes. */
  static TypeOpFunction funcTable[TypeFlagsSize][TypeOpSize];

  void setType(TypeFlags Type) {
    type = Type;
    if (isAmbiguous(Type)) {
      swapabbleMatch = OpMatchDefault;
      swapabbleEnsure = OpEnsureDefault;
      return;
    }
    size_t flagIndex = __builtin_ctz(static_cast<std::uint64_t>(Type));
    swapabbleMatch = funcTable[flagIndex][OpMatch];
    swapabbleEnsure = funcTable[flagIndex][OpEnsure];
  }
public:
  NodeType(TypeFlags Type) : swapabbleMatch(nullptr), swapabbleEnsure(nullptr) {
    setType(Type);
  }

  NodeType(NodeType *nt) : swapabbleMatch(nullptr), swapabbleEnsure(nullptr) {
    setType(nt->type);
    if (type == TypeVec) {
      childTypes = nt->childTypes;
    } else if (type == TypeFunc) {
      childTypes = nt->childTypes;
      retType = nt->retType;
    }
  }

  bool isType(TypeFlags Type) {
    return type == Type;
  }

  void setNumVecChildren(std::size_t numChildren) {
    assert((type == TypeVec) && "Only vector types can store children types!");
    childTypes.resize(numChildren);
  }

  std::size_t getNumVecChildren() {
    assert((type == TypeVec) && "Only vector types can store children types!");
    return childTypes.size();
  }

  void setVecChildType(std::size_t Index, NodeType *childType) {
    assert((type == TypeVec) && "Only vector types can store children types!");
    childTypes[Index] = childType;
  }

  NodeType *getVecChildType(std::size_t Index) {
    assert((type == TypeVec) && "Only vector types can store children types!");
    return childTypes[Index];
  }

  void setNumFuncParams(std::size_t numParams) {
    assert((type == TypeFunc) && "Only function types can store param types!");
    childTypes.resize(numParams);
  }

  std::size_t getNumFuncParams() {
    assert((type == TypeFunc) && "Only function types can store param types!");
    return childTypes.size();
  }

  void setFuncParamType(std::size_t Index, NodeType *paramType) {
    assert((type == TypeFunc) && "Only function types can store param types!");
    childTypes[Index] = paramType;
  }

  NodeType *getFuncParamType(std::size_t Index) {
    assert((type == TypeFunc) && "Only function types can store param types!");
    return childTypes[Index];
  }

  void setFuncRetType(NodeType *retType) {
    assert((type == TypeFunc) && "Only function types can store ret type!");
    this->retType = retType;
  }

  NodeType *getFuncRetType() {
    assert((type == TypeFunc) && "Only function types can store ret type!");
    return retType;
  }

  // Here allowAmbiguity refers to whether or not we are allowing the mutually
  // ensured type to be ambiguous, and not whether we are allowing a and b to 
  // be ambiguous. Hence we do an && and not an || in the ambiguity condition.
  static bool mutuallyEnsure(NodeType *a, NodeType *b, bool allowAmbiguity = false) {
    if ((!allowAmbiguity && (isAmbiguous(a) && isAmbiguous(b))) || !a->match(b)) {
      return false;
    }
  
    TypeFlags mutualFlags = a->type & b->type;
    a->setType(mutualFlags);
    b->setType(mutualFlags);
    return true;
  }
};

inline bool NodeType::OpMatchVec(NodeType *a, NodeType *b) {
  if (!OpMatchDefault(a, b) || (a->childTypes.size() != b->childTypes.size())) {
    return false;
  }
  for (std::size_t i = 0; i < a->childTypes.size(); i++) {
    if (!a->childTypes[i]->ensure(b->childTypes[i])) {
      return false;
    }
  }
  return true;
}

inline bool NodeType::OpMatchFunc(NodeType *a, NodeType *b) {
  if (!OpMatchDefault(a, b) || (a->childTypes.size() != b->childTypes.size())) {
    return false;
  }
  if (!OpMatchDefault(a->retType, b->retType)) {
    return false;
  }
  for (std::size_t i = 0; i < a->childTypes.size(); i++) {
    if (!a->childTypes[i]->ensure(b->childTypes[i])) {
      return false;
    }
  }
  return true;
}

inline NodeType::TypeOpFunction NodeType::funcTable[TypeFlagsSize][TypeOpSize] = {
  /* TypeUndefined */ {
    /* OpMatch */ +[](NodeType *a, NodeType *b){ return false; },
    /* OpEnsure */ +[](NodeType *a, NodeType *b){ return false; },
  },
  /* TypeBool */ {
    /* OpMatch */ OpMatchDefault,
    /* OpEnsure */ OpEnsureDefault,
  },
  /* TypeInt */ {
    /* OpMatch */ OpMatchDefault,
    /* OpEnsure */ OpEnsureDefault,
  },
  /* TypeVoid */ {
    /* OpMatch */ OpMatchDefault,
    /* OpEnsure */ OpEnsureDefault,
  },
  /* TypeVec */ {
    /* OpMatch */ OpMatchVec,
    /* OpEnsure */ OpEnsureDefault,
  },
  /* TypeFunc */ {
    /* OpMatch */ OpMatchFunc,
    /* OpEnsure */ OpEnsureDefault,
  },
};


class Program : public AST {
  AST *E;
  
public:
  std::map<StringRef, AST*> Funcs;
  Program(AST *E) : Program(E, {}) {};
  Program(AST *E, std::map<StringRef, AST*> Funcs) : AST("Program"), E(E), Funcs(Funcs) {};

  ASTKind getKind() const override { return ASTKind::Program; }
  static bool classof(const AST *A) {
    return A->getKind() == ASTKind::Program;
  }

  AST *getExpr() const { return E; };
  AST *getFunc(StringRef FuncName) const { return Funcs.at(FuncName); };
  bool isFunc(StringRef FuncName) const { return Funcs.find(FuncName) != Funcs.end(); };

  template<typename Visitor>
  auto accept(Visitor &v) -> decltype(v.visit(*this)) {
    if constexpr (std::is_same_v<decltype(v.visit(*this)), NodeType*>) {
      NodeType *nt = v.visit(*this);
      this->typeInfo = nt;
      return nt;
    } else {
      return v.visit(*this);
    }
  }
};

template <typename Tag, typename T>
class Literal : public AST {
  using ExpectedType = typename LiteralTraits<Tag>::OperandType;
  static_assert(std::is_same_v<ExpectedType, T>, "Literal<T> is instantiated with incorrect type");

private:
  T Value;
  
public:
  Literal(T value) : AST(Tag::value), Value(value) {}
  
  ASTKind getKind() const override { return TagToASTKind<Tag>::value; }
  static bool classof(const AST *A) {
    return A->getKind() == TagToASTKind<Tag>::value;
  }
  
  T getValue() const { return Value; }

  template<typename Visitor>
  auto accept(Visitor &v) -> decltype(v.visit(*this)) {
    if constexpr (std::is_same_v<decltype(v.visit(*this)), NodeType*>) {
      NodeType *nt = v.visit(*this);
      this->typeInfo = nt;
      return nt;
    } else {
      return v.visit(*this);
    }
  }
};

template <typename Tag>
class Literal<Tag, void> : public AST {
private:
public:
  Literal() : AST("VoidLiteral") {}
  
  ASTKind getKind() const override { return TagToASTKind<Tag>::value; }
  static bool classof(const AST *A) {
    return A->getKind() == TagToASTKind<Tag>::value;
  }
  
  void getValue() const { assert(false && "getValue() should not be called on Literal<void>"); }

  template<typename Visitor>
  auto accept(Visitor &v) -> decltype(v.visit(*this)) {
    if constexpr (std::is_same_v<decltype(v.visit(*this)), NodeType*>) {
      NodeType *nt = v.visit(*this);
      this->typeInfo = nt;
      return nt;
    } else {
      return v.visit(*this);
    }
  }
};

template <typename Tag, typename... Types>
class Prim : public AST {
  using ExpectedTypes = typename PrimTraits<Tag>::OperandTypes;
  using PassedTypes = std::tuple<Types...>;
  static_assert(is_same_tuple<ExpectedTypes, PassedTypes>::value, "Prim<Types...> instantiated with invalid type combination");

private:
  std::tuple<Types...> params;
public:
  Prim(Types... args) : AST(Tag::value), params(std::make_tuple(args...)) {}
  
  ASTKind getKind() const override { return TagToASTKind<Tag>::value; }
  static bool classof(const AST *A) {
    return A->getKind() == TagToASTKind<Tag>::value;
  }
  
  template <std::size_t N>
  auto getParam() const {
    return std::get<N>(params);
  }

  template<typename Visitor>
  auto accept(Visitor &v) -> decltype(v.visit(*this)) {
    if constexpr (std::is_same_v<decltype(v.visit(*this)), NodeType*>) {
      NodeType *nt = v.visit(*this);
      this->typeInfo = nt;
      return nt;
    } else {
      return v.visit(*this);
    }
  }
};

#endif