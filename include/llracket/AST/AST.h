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
class Var;
class Vector;
class NodeType;

template <typename Derived, typename RetType = NodeType*>
class ASTVisitorCRTP {
public:
  RetType visit(Program &node) {
    return static_cast<Derived*>(this)->visitProgram(node);
  }
  RetType visit(Var &node) {
    return static_cast<Derived*>(this)->visitVar(node);
  }
  RetType visit(Vector &node) {
    return static_cast<Derived*>(this)->visitVector(node);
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

class AST {
public:
  NodeType *typeInfo;
  std::string name;
  AST(const std::string &name) : name(name), typeInfo(nullptr) {}
  virtual ~AST() {}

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

template <typename Tuple1, typename Tuple2> struct is_same_tuple : std::false_type {};

template <typename... T1s, typename... T2s>
struct is_same_tuple<std::tuple<T1s...>, std::tuple<T2s...>>
  : std::bool_constant<(std::is_same_v<T1s, T2s> && ...)> {};

#define DEFINE_LITERAL_TRAITS(TAG, TYPE)                                                                    \
    inline constexpr char LiteralName##TAG[] = "Literal" #TAG;                                              \
    struct LiteralTag##TAG : StringTag<LiteralName##TAG> {};                                                \
    template <>                                                                                             \
    struct LiteralTraits<LiteralTag##TAG> { using OperandType = TYPE; };                                    \
    using Literal##TAG = Literal<LiteralTag##TAG, LiteralTraits<LiteralTag##TAG>::OperandType>;

#define DEFINE_PRIM_TRAITS(ARITY, TAG, ...)                                                                 \
    inline constexpr char Prim##ARITY##OpName##TAG[] = "Prim" #TAG;                                         \
    struct Prim##ARITY##OpTag##TAG : StringTag<Prim##ARITY##OpName##TAG> {};                                \
    template <>                                                                                             \
    struct PrimTraits<Prim##ARITY##OpTag##TAG> { using OperandTypes = std::tuple<__VA_ARGS__>; };           \
    using Prim##ARITY##TAG = Prim<Prim##ARITY##OpTag##TAG, __VA_ARGS__>;

/*
The Void literal is defined as an overloaded instance of Literal due to the inherent
limitation of the void type not being able to be a parameter to a function.
*/

DEFINE_LITERAL_TRAITS(Int, int)
DEFINE_LITERAL_TRAITS(Bool, bool)
DEFINE_LITERAL_TRAITS(Void, void)
DEFINE_LITERAL_TRAITS(Vector, std::vector<AST*>)

DEFINE_PRIM_TRAITS(Nullary, Read)

DEFINE_PRIM_TRAITS(Unary, Minus, AST*)
DEFINE_PRIM_TRAITS(Unary, LogNot, AST*)
DEFINE_PRIM_TRAITS(Unary, VecLen, AST*)
DEFINE_PRIM_TRAITS(Unary, VarRef, llvm::StringRef)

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

DEFINE_PRIM_TRAITS(Ternary, VecSet, AST*, LiteralInt*, AST*)
DEFINE_PRIM_TRAITS(Ternary, If, AST*, AST*, AST*)

#undef DEFINE_LITERAL_TRAITS
#undef DEFINE_PRIM_TRAITS

class NodeType {
private:
  using TypeOpFunction = bool (*)(NodeType*, NodeType*);

  /* These functions get swapped when the type changes. */
  TypeOpFunction swapabbleMatch = +[](NodeType *a, NodeType *b){
    assert(false && "This shouldn't have been reached.");
    return false;
  };
  TypeOpFunction swapabbleEnsure = +[](NodeType *a, NodeType *b){
    assert(false && "This shouldn't have been reached.");
    return false;
  };
public:
  /* Allowed Type Flags */
  enum TypeFlags { 
    TypeUndefined = 1ULL << 0,
    TypeBool = 1ULL << 1,
    TypeInt = 1ULL << 2,
    TypeVoid = 1ULL << 3,
    TypeVec = 1ULL << 4,
    TypeFlagsSize = 5,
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
  void setType(TypeFlags Type);
  
  /* The type of the node. */
  TypeFlags type;

  static inline bool OpMatchDefault(NodeType *a, NodeType *b) {
    return a->type & b->type;
  }

  static bool OpEnsureDefault(NodeType *a, NodeType *b) {
    if (!a->match(b)) {
      return false;
    }
    a->setType(a->type & b->type);
    return true;
  }

  /* Contains child node types. Only needed for TypeVec. */
  std::vector<NodeType*> childTypes;

  /* Lookup table to swap class methods when type changes. */
  static constexpr TypeOpFunction funcTable[TypeFlagsSize][TypeOpSize] = {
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
      /* OpMatch */ +[](NodeType *a, NodeType *b){
        if (!OpMatchDefault(a, b) || (a->childTypes.size() != b->childTypes.size())) {
          return false;
        }
        for (std::size_t i = 0; i < a->childTypes.size(); i++) {
          // All vector children are ensured so match is sufficient.
          if (a->childTypes[i]->match(b->childTypes[i])) {
            return false;
          }
        }
        return true;
      },
      /* OpEnsure */ OpEnsureDefault,
    },
  };

  void setType(TypeFlags Type) {
    if (isAmbiguous(Type)) {
      assert((Type == (TypeInt & TypeBool)) && "The only possible ambiguous type is int/bool!");
      swapabbleMatch = OpMatchDefault;
      swapabbleEnsure = OpEnsureDefault;
      return;
    }
    size_t flagIndex = __builtin_ctz(static_cast<std::uint64_t>(Type));
    swapabbleMatch = funcTable[flagIndex][OpMatch];
    swapabbleEnsure = funcTable[flagIndex][OpEnsure];
  }
public:
  NodeType(TypeFlags Type) {
    setType(Type);
  }

  NodeType(NodeType *nt) {
    setType(nt->type);
  }

  bool isType(TypeFlags Type) {
    return type == Type;
  }

  void setNumVecChildren(std::size_t numChildren) {
    assert((type == TypeVoid) && "Only vector types can store children types!");
    childTypes.resize(numChildren);
  }

  std::size_t getNumVecChildren() {
    assert((type == TypeVoid) && "Only vector types can store children types!");
    return childTypes.size();
  }

  void setVecChildType(std::size_t Index, NodeType *childType) {
    assert((type == TypeVoid) && "Only vector types can store children types!");
    childTypes[Index] = childType;
  }

  NodeType *getVecChildType(std::size_t Index) {
    assert((type == TypeVoid) && "Only vector types can store children types!");
    return childTypes[Index];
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


class Program : public AST {
  AST *E;
  ProgramInfo Info;

public:
  Program(AST *E) : Program(E, ProgramInfo()) {};
  Program(AST *E, ProgramInfo Info) : AST("Program"), E(E), Info(Info) {};

  AST *getExpr() const { return E; };
  ProgramInfo getInfo() const { return Info; };

  template<typename Visitor>
  auto accept(Visitor &v) -> decltype(v.visit(*this)) {
    NodeType *nt = v.visit(*this);
    this->typeInfo = nt;
    return nt;
  }
};

template <typename Tag, typename T>
class Literal : public AST {
  using ExpectedType = typename LiteralTraits<Tag>::OperandType;
  using PassedType = std::tuple<T>;
  static_assert(is_same_tuple<ExpectedType, PassedType>::value, "Literal<T> is only allowed for int and bool");

private:
  T Value;
  Literal(T value) : AST(Tag::value), Value(value) {}

public:
  T getValue() const { return Value; }

  template<typename Visitor>
  auto accept(Visitor &v) -> decltype(v.visit(*this)) {
    NodeType *nt = v.visit(*this);
    this->typeInfo = nt;
    return nt;
  }

  template <typename FriendType>
  static friend Literal<Tag, FriendType> make_literal(FriendType value) {
    static_assert(std::is_same_v<FriendType, T>, "Invalid Literal type");
    return Literal<Tag, FriendType>(value);
  }
};

template <typename Tag>
class Literal<Tag, void> : public AST {
private:
  Literal() : AST("VoidLiteral") {}
public:
  void getValue() const { assert(false && "getValue() should not be called on Literal<void>"); }

  template<typename Visitor>
  auto accept(Visitor &v) -> decltype(v.visit(*this)) {
    NodeType *nt = v.visit(*this);
    this->typeInfo = nt;
    return nt;
  }

  static friend Literal<Tag, void> make_literal() {
    return Literal<Tag, void>();
  }
};

template <typename Tag, typename... Types>
class Prim : public AST {
  using ExpectedTypes = typename PrimTraits<Tag>::OperandTypes;
  using PassedTypes = std::tuple<Types...>;
  static_assert(is_same_tuple<ExpectedTypes, PassedTypes>::value, "Prim<Types...> instantiated with invalid type combination");

private:
  TokenKind Op;
  std::tuple<Types...> params;
  Prim(TokenKind op, Types... args) : AST(Tag::value), Op(op), params(std::make_tuple(args...)) {}
public:
  template <std::size_t N>
  auto getParam() const {
    return std::get<N>(params);
  }

  template<typename Visitor>
  auto accept(Visitor &v) -> decltype(v.visit(*this)) {
    NodeType *nt = v.visit(*this);
    this->typeInfo = nt;
    return nt;
  }

  template <typename TagParam = Tag, typename... FriendTypes>
  static friend Prim<TagParam, FriendTypes...> make_prim(TokenKind op, FriendTypes... args) {
    return Prim<TagParam, FriendTypes...>(op, args...);
  }
};

class Var : public AST {
  llvm::StringRef name;
  AST *data;

public:
  Var(llvm::StringRef Name) : Var(Name, nullptr) {}
  Var(llvm::StringRef Name, AST* Data) : AST("Var"), name(Name), data(Data) {}

  llvm::StringRef getName() const { return name; }
  AST *getData() const { return data; }

  template<typename Visitor>
  auto accept(Visitor &v) -> decltype(v.visit(*this)) {
    NodeType *nt = v.visit(*this);
    this->typeInfo = nt;
    return nt;
  }
};

#endif