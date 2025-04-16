#include "llracket/Parser/Parser.h"
#include "llracket/AST/AST.h"
#include "llracket/Lexer/Token.h"
#include <llvm/Support/Casting.h>
#include <llvm/Support/raw_ostream.h>

using namespace llracket;
using tok::TokenKind;

AST *Parser::parse() {
  Program *P = new Program(parseExpr());
  AST *Res = llvm::dyn_cast<AST>(P);
  expect(TokenKind::eof);
  return Res;
}

AST *Parser::parseExpr() {
  auto ErrorHandler = [this]() {
    Diags.report(Tok.getLocation(), diag::err_unexpected_token, Tok.getText());
    skipUntil(tok::r_paren);
    return nullptr;
  };

  if (Tok.is(TokenKind::integer_literal)) {
    int val;
    Tok.getText().getAsInteger(10, val);
    auto ret = new LiteralInt(val);
    advance();
    return ret;
  }

  if (Tok.is(TokenKind::boolean_literal)) {
    auto ret = new LiteralBool(Tok.getText() == "#t" ? true : false);
    advance();
    return ret;
  }

  if (Tok.is(TokenKind::kw_type_void)) {
    auto ret = new LiteralVoid();
    advance();
    return ret;
  }

  if (Tok.is(TokenKind::var)) {
    auto ret = new PrimUnaryVarRef(Tok.getText());
    advance();
    return ret;
  }

  if (!consume(TokenKind::l_paren))
    return ErrorHandler();

  if (Tok.is(TokenKind::kw_let)) {
    advance();
    
    if (!consume(TokenKind::l_paren) || !consume(TokenKind::l_sqparen))
      return ErrorHandler();
    if (!expect(TokenKind::var))
      return ErrorHandler();
    
    StringRef name = Tok.getText();
    advance();

    auto data = parseExpr();
    if (!consume(TokenKind::r_sqparen) || !consume(TokenKind::r_paren))
      return ErrorHandler();
    auto body = parseExpr();
    if (!consume(TokenKind::r_paren))
      return ErrorHandler();
    return new PrimBinaryLet(new PrimBinaryVarDef(name, data), body);
  }

  if (Tok.is(TokenKind::kw_set)) {
    advance();
    
    auto name = parseExpr();
    advance();

    auto data = parseExpr();

    if (!consume(TokenKind::r_paren))
      return ErrorHandler();

    return new PrimBinarySet(llvm::dyn_cast<PrimUnaryVarRef>(name), data);
  }

  if (Tok.is(TokenKind::kw_begin)) {
    advance();

    std::vector<AST*> exprs;
    while (Tok.getKind() != TokenKind::r_paren) {
      exprs.push_back(parseExpr());
    }

    if (!consume(TokenKind::r_paren))
      return ErrorHandler();

    if (exprs.size() == 0)
      return ErrorHandler();
    
    auto last = exprs.back();
    exprs.pop_back();
    return new PrimBinaryBegin(exprs, last);
  }

  if (Tok.is(TokenKind::kw_loop_while)) {
    advance();
    
    auto cond = parseExpr();
    auto body = parseExpr();
    
    if (!consume(TokenKind::r_paren))
      return ErrorHandler();
    
    return new PrimBinaryWhile(cond, body);
  }

  if (Tok.is(TokenKind::kw_cond_if)) {
    advance();

    auto cond = parseExpr();
    auto br1 = parseExpr();
    auto br2 = parseExpr();

    if (!consume(TokenKind::r_paren))
      return ErrorHandler();

    return new PrimTernaryIf(cond, br1, br2);
  }

  if (Tok.is(TokenKind::kw_vec_init)) {
    advance();

    std::vector<AST*> exprs;
    while (Tok.getKind() != TokenKind::r_paren) {
      exprs.push_back(parseExpr());
    }

    if (!consume(TokenKind::r_paren))
      return ErrorHandler();
    
    return new LiteralVector(exprs);
  }

  if (Tok.is(TokenKind::kw_vec_len)) {
    advance();

    auto vec = parseExpr();

    if (!consume(TokenKind::r_paren))
      return ErrorHandler();
    
    return new PrimUnaryVecLen(vec);
  }

  if (Tok.is(TokenKind::kw_vec_ref)) {
    advance();

    auto vec = parseExpr();
    auto idx = parseExpr();

    if (!consume(TokenKind::r_paren))
      return ErrorHandler();

    return new PrimBinaryVecRef(vec, llvm::dyn_cast<LiteralInt>(idx));
  }

  if (Tok.is(TokenKind::kw_vec_set)) {
    advance();

    auto vec = parseExpr();
    auto idx = parseExpr();
    auto data = parseExpr();

    if (!consume(TokenKind::r_paren))
      return ErrorHandler();

    return new PrimTernaryVecSet(vec, llvm::dyn_cast<LiteralInt>(idx), data);
  }

  if (Tok.is(TokenKind::log_and)) {
    advance();
    
    auto a = parseExpr();
    auto b = parseExpr();
    
    if (!consume(TokenKind::r_paren))
      return ErrorHandler();
    
    return new PrimTernaryIf(a, new PrimTernaryIf(b, new LiteralBool(true), new LiteralBool(false)), new LiteralBool(false));
  }

  if (Tok.is(TokenKind::log_or)) {
    advance();
    
    auto a = parseExpr();
    auto b = parseExpr();
    
    if (!consume(TokenKind::r_paren))
      return ErrorHandler();
    
    return new PrimTernaryIf(a, new LiteralBool(true), new PrimTernaryIf(b, new LiteralBool(true), new LiteralBool(false)));
  }

  if (Tok.is(TokenKind::plus)) {
    advance();

    auto a = parseExpr();
    auto b = parseExpr();
    
    if (!consume(TokenKind::r_paren))
      return ErrorHandler();
    
    return new PrimBinaryPlus(a, b);
  }

  if (Tok.is(TokenKind::cmp_equal)) {
    advance();

    auto a = parseExpr();
    auto b = parseExpr();
    
    if (!consume(TokenKind::r_paren))
      return ErrorHandler();
    
    return new PrimBinaryEqual(a, b);
  }

  if (Tok.is(TokenKind::cmp_lt)) {
    advance();

    auto a = parseExpr();
    auto b = parseExpr();
    
    if (!consume(TokenKind::r_paren))
      return ErrorHandler();
    
    return new PrimBinaryCmpLT(a, b);
  }

  if (Tok.is(TokenKind::cmp_gt)) {
    advance();

    auto a = parseExpr();
    auto b = parseExpr();
    
    if (!consume(TokenKind::r_paren))
      return ErrorHandler();
    
    return new PrimBinaryCmpGT(a, b);
  }

  if (Tok.is(TokenKind::cmp_lte)) {
    advance();

    auto a = parseExpr();
    auto b = parseExpr();
    
    if (!consume(TokenKind::r_paren))
      return ErrorHandler();
    
    return new PrimBinaryCmpLTE(a, b);
  }

  if (Tok.is(TokenKind::cmp_gte)) {
    advance();

    auto a = parseExpr();
    auto b = parseExpr();
    
    if (!consume(TokenKind::r_paren))
      return ErrorHandler();
    
    return new PrimBinaryCmpGTE(a, b);
  }

  if (Tok.is(TokenKind::log_not)) {
    advance();
    
    auto a = parseExpr();
    
    if (!consume(TokenKind::r_paren))
      return ErrorHandler();
    
      return new PrimUnaryLogNot(a);
  }

  if (Tok.is(TokenKind::read)) {
    advance();

    if (!consume(TokenKind::r_paren))
      return ErrorHandler();

      return new PrimNullaryRead();
  }

  if (Tok.is(TokenKind::minus)) {
    advance();

    auto a = parseExpr();

    if (Tok.is(TokenKind::r_paren)) {
      advance();
      return new PrimUnaryMinus(a);
    }

    auto b = parseExpr();
    if (!consume(TokenKind::r_paren))
      return ErrorHandler();
    return new PrimBinaryMinus(a, b);
  }

  return ErrorHandler();
}
