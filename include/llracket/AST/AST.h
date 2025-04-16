#ifndef LLRACKET_AST_AST_H
#define LLRACKET_AST_AST_H

#include "llracket/Lexer/Token.h"
#include <any>
#include <bit>
#include <llvm/ADT/StringMap.h>
#include <llvm/ADT/StringRef.h>
#include <vector>
#include <map>

class AST;
class Program;
typedef llvm::StringMap<std::any> ProgramInfo;
template <typename Tag, typename T> class Literal;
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
    struct LiteralTraits<LiteralTag##TAG> { using OperandType = TYPE; };

#define DEFINE_PRIM_TRAITS(ARITY, TAG, ...)                                                                 \
    inline constexpr char Prim##ARITY##OpName##TAG[] = "Prim" #TAG;                                         \
    struct Prim##ARITY##OpTag##TAG : StringTag<Prim##ARITY##OpName##TAG> {};                                \
    template <>                                                                                             \
    struct PrimTraits<Prim##ARITY##OpTag##TAG> { using OperandTypes = std::tuple<__VA_ARGS__>; };

#define LITERAL_TYPEDEF(TAG) Literal<LiteralTag##TAG, LiteralTraits<LiteralTag##TAG>::OperandType>

/*
The Void literal is defined as an overloaded instance of Literal due to the inherent
limitation of the void type not being able to be a parameter to a function.
*/

DEFINE_LITERAL_TRAITS(Int, int)
DEFINE_LITERAL_TRAITS(Bool, bool)
DEFINE_LITERAL_TRAITS(Vector, std::vector<AST*>)

DEFINE_PRIM_TRAITS(Nullary, Read)

DEFINE_PRIM_TRAITS(Unary, Set, Var*)
DEFINE_PRIM_TRAITS(Unary, Minus, AST*)
DEFINE_PRIM_TRAITS(Unary, LogNot, AST*)
DEFINE_PRIM_TRAITS(Unary, VarRef, StringRef)
DEFINE_PRIM_TRAITS(Unary, VecLen, LITERAL_TYPEDEF(Vector))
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
DEFINE_PRIM_TRAITS(Binary, VecRef, LITERAL_TYPEDEF(Vector), LITERAL_TYPEDEF(Int))

DEFINE_PRIM_TRAITS(Ternary, VecSet, LITERAL_TYPEDEF(Vector), LITERAL_TYPEDEF(Int), AST*)
DEFINE_PRIM_TRAITS(Ternary, If, AST*, AST*, AST*)

#undef LITERAL_TYPEDEF
#undef DEFINE_LITERAL_TRAITS
#undef DEFINE_PRIM_TRAITS

class NodeType {
private:
  using TypeOpFunction = bool (*)(NodeType&, NodeType&);

  /* These functions get swapped when the type changes. */
  TypeOpFunction swapabbleMatch = +[](NodeType &a, NodeType &b){
    assert(false && "This shouldn't have been reached.");
    return false;
  };
  TypeOpFunction swapabbleEnsure = +[](NodeType &a, NodeType &b){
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

  inline static bool isAmbiguous(NodeType &nt) {
    return isAmbiguous(nt.type); 
  }

  /* Allowed Type Operations*/
  enum TypeOp { OpMatch, OpEnsure, TypeOpSize };

  bool match(NodeType& nt) { return this->swapabbleMatch(*this, nt); };
  bool ensure(NodeType& nt) { return this->swapabbleEnsure(*this, nt); };
private:
  void setType(TypeFlags Type);
  
  /* The type of the node. */
  TypeFlags type;

  static inline bool OpMatchDefault(NodeType &a, NodeType &b) {
    return a.type & b.type;
  }

  static bool OpEnsureDefault(NodeType &a, NodeType &b) {
    if (!a.match(b)) {
      return false;
    }
    a.setType(a.type & b.type);
    return true;
  }

  /* Contains child node types. Only needed for TypeVec. */
  std::vector<NodeType*> childTypes;

  /* Lookup table to swap class methods when type changes. */
  static constexpr TypeOpFunction funcTable[TypeFlagsSize][TypeOpSize] = {
    /* TypeUndefined */ {
      /* OpMatch */ +[](NodeType &a, NodeType &b){ return false; },
      /* OpEnsure */ +[](NodeType &a, NodeType &b){ return false; },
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
      /* OpMatch */ +[](NodeType &a, NodeType &b){
        if (!OpMatchDefault(a, b) || (a.childTypes.size() != b.childTypes.size())) {
          return false;
        }
        for (std::size_t i = 0; i < a.childTypes.size(); i++) {
          // All vector children are ensured so match is sufficient.
          if (a.childTypes[i]->match(*b.childTypes[i])) {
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
      this->swapabbleMatch = OpMatchDefault;
      this->swapabbleEnsure = OpEnsureDefault;
      return;
    }
    size_t flagIndex = __builtin_ctz(static_cast<std::uint64_t>(Type));
    this->swapabbleMatch = funcTable[flagIndex][OpMatch];
    this->swapabbleEnsure = funcTable[flagIndex][OpEnsure];
  }
public:
  NodeType(TypeFlags Type) {
    setType(Type);
  }

  void setNumVecChildren(std::size_t numChildren) {
    assert((this->type == TypeVoid) && "Only vector types can store children types!");
    this->childTypes.resize(numChildren);
  }

  void storeVecChildType(std::size_t index, NodeType* type) {
    assert((this->type == TypeVoid) && "Only vector types can store children types!");
    this->childTypes[index] = type;
  }

  // Here allowAmbiguity refers to whether or not we are allowing the mutually
  // ensured type to be ambiguous, and not whether we are allowing a and b to 
  // be ambiguous. Hence we do an && and not an || in the ambiguity condition.
  static bool mutuallyEnsure(NodeType &a, NodeType &b, bool allowAmbiguity = false) {
    if ((!allowAmbiguity && (isAmbiguous(a) && isAmbiguous(b))) || !a.match(b)) {
      return false;
    }
  
    TypeFlags mutualFlags = a.type & b.type;
    a.setType(mutualFlags);
    b.setType(mutualFlags);
    return true;
  }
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
  AST *E;
  ProgramInfo Info;

public:
  Program(AST *E) : Program(E, ProgramInfo()) {};
  Program(AST *E, ProgramInfo Info) : AST("Program"), E(E), Info(Info) {};

  AST *getExpr() const { return E; };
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
  using ExpectedType = LiteralTraits<Tag>::OperandType;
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
  static friend Literal<Tag, FriendType> make_literal(FriendType value) {
    static_assert(is_valid_literal<FriendType>::value, "Invalid Literal type");
    return Literal<Tag, FriendType>(value);
  }

  virtual SemaInfo *accept(ASTVisitor<SemaInfo*> &V) override {
    SemaInfo *S = V.visit(*this);
    this->typeInfo = S;
    return S;
  }
  virtual void accept(ASTVisitor<void> &V) override { V.visit(*this); };
};

template <typename Tag>
class Literal<Tag, void> : public AST {
private:
  Literal() : AST(VoidLiteralTag::value) {}
public:
  void getValue() const { assert(false && "getValue() should not be called on Literal<void>"); }

  virtual SemaInfo* accept(ASTVisitor<SemaInfo*>& V) override {
      SemaInfo* S = V.visit(*this);
      return S;
  }

  virtual void accept(ASTVisitor<void>& V) override { V.visit(*this); }

  static friend Literal<Tag, void> make_literal() {
      return Literal<Tag, void>();
  }

  virtual SemaInfo *accept(ASTVisitor<SemaInfo*> &V) override {
    SemaInfo *S = V.visit(*this);
    this->typeInfo = S;
    return S;
  }
  virtual void accept(ASTVisitor<void> &V) override { V.visit(*this); };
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
  static friend Prim<TagParam, FriendTypes...> make_prim(TokenKind op, FriendTypes... args) {
    static_assert(Prim<TagParam, FriendTypes...>::template is_valid_prim_type<FriendTypes...>::value, "Invalid Prim type combination");
    return Prim<TagParam, FriendTypes...>(op, args...);
  }

  virtual SemaInfo *accept(ASTVisitor<SemaInfo*> &V) override {
    SemaInfo *S = V.visit(*this);
    this->typeInfo = S;
    return S;
  }
  virtual void accept(ASTVisitor<void> &V) override { V.visit(*this); };
};

class Var : public AST {
  StringRef name;
  AST *data;

public:
  Var(StringRef Name) : Var(Name, NULL) {};
  Var(StringRef Name, AST* Data) : AST("Var"), name(Name), data(Data) {};

  StringRef getName() const { return name; };
  AST *getData() const { return data; };

  virtual SemaInfo *accept(ASTVisitor<SemaInfo*> &V) override {
    SemaInfo *S = V.visit(*this);
    this->typeInfo = S;
    return S;
  }
  virtual void accept(ASTVisitor<void> &V) override { V.visit(*this); };
};

class Vector : public AST {
  std::vector<AST*> data;

public:
  Vector(std::vector<AST*> Data) : AST("Vector"), data(Data) {};

  std::vector<AST*> getData() const { return data; };

  virtual SemaInfo *accept(ASTVisitor<SemaInfo*> &V) override {
    SemaInfo *S = V.visit(*this);
    this->typeInfo = S;
    return S;
  }
  virtual void accept(ASTVisitor<void> &V) override { V.visit(*this); };
};

#endif