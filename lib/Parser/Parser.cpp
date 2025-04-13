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

Expr *Parser::parseExpr() {
  auto ErrorHandler = [this]() {
    Diags.report(Tok.getLocation(), diag::err_unexpected_token, Tok.getText());
    skipUntil(tok::r_paren);
    return nullptr;
  };

  if (Tok.is(TokenKind::integer_literal)) {
    Int *Ret = new Int(Tok.getText());
    advance();
    return Ret;
  }

  if (Tok.is(TokenKind::boolean_literal)) {
    Bool *Ret = new Bool(Tok.getText());
    advance();
    return Ret;
  }

  if (Tok.is(TokenKind::kw_type_void)) {
    Void *Ret = new Void();
    advance();
    return Ret;
  }

  if (Tok.is(TokenKind::var)) {
    Var *Ret = new Var(Tok.getText());
    advance();
    return Ret;
  }

  if (!consume(TokenKind::l_paren))
    return ErrorHandler();

  if (Tok.is(TokenKind::kw_let)) {
    advance();
    
    if (!consume(TokenKind::l_paren) || !consume(TokenKind::l_sqparen))
      return ErrorHandler();
    if (!expect(TokenKind::var))
      return ErrorHandler();
    
    StringRef VarName = Tok.getText();
    advance();

    Expr *EVar = parseExpr();
    if (!consume(TokenKind::r_sqparen) || !consume(TokenKind::r_paren))
      return ErrorHandler();
    Expr *EBody = parseExpr();
    if (!consume(TokenKind::r_paren))
      return ErrorHandler();
    return new Prim(TokenKind::kw_let, VarName, EVar, EBody);
  }

  if (Tok.is(TokenKind::kw_set)) {
    advance();
    
    StringRef VarName = Tok.getText();
    advance();

    Expr *EVar = parseExpr();

    if (!consume(TokenKind::r_paren))
      return ErrorHandler();

    return new Prim(TokenKind::kw_set, VarName, EVar);
  }

  if (Tok.is(TokenKind::kw_begin)) {
    advance();

    std::vector<Expr*> exprs;
    while (Tok.getKind() != TokenKind::r_paren) {
      exprs.push_back(parseExpr());
    }

    if (!consume(TokenKind::r_paren))
      return ErrorHandler();

    if (exprs.size() == 0)
      return ErrorHandler();
    
    Expr *last = exprs.back();
    exprs.pop_back();
    return new Begin(exprs, last);
  }

  if (Tok.is(TokenKind::kw_loop_while)) {
    advance();
    
    Expr *cond = parseExpr();
    Expr *body = parseExpr();
    
    if (!consume(TokenKind::r_paren))
      return ErrorHandler();
    
    return new Prim(TokenKind::kw_loop_while, cond, body);
  }

  if (Tok.is(TokenKind::kw_cond_if)) {
    advance();

    Expr *E1 = parseExpr();
    Expr *E2 = parseExpr();
    Expr *E3 = parseExpr();

    if (!consume(TokenKind::r_paren))
      return ErrorHandler();

    return new Prim(TokenKind::kw_cond_if, E1, E2, E3);
  }

  if (Tok.is(TokenKind::kw_vec_init)) {
    advance();

    std::vector<Expr*> exprs;
    while (Tok.getKind() != TokenKind::r_paren) {
      exprs.push_back(parseExpr());
    }

    if (!consume(TokenKind::r_paren))
      return ErrorHandler();
    
    return new Begin(exprs, NULL);
  }

  if (Tok.is(TokenKind::kw_vec_len)) {
    advance();

    Expr *Vec = parseExpr();

    if (!consume(TokenKind::r_paren))
      return ErrorHandler();
    
    return new Prim(TokenKind::kw_vec_len, Vec);
  }

  if (Tok.is(TokenKind::kw_vec_ref)) {
    advance();

    Expr *Vec = parseExpr();
    Expr *Int = parseExpr();

    if (!consume(TokenKind::r_paren))
      return ErrorHandler();

    return new Prim(TokenKind::kw_vec_ref, Vec, Int);
  }

  if (Tok.is(TokenKind::kw_vec_set)) {
    advance();

    Expr *Vec = parseExpr();
    Expr *Int = parseExpr();
    Expr *E = parseExpr();

    if (!consume(TokenKind::r_paren))
      return ErrorHandler();

    return new Prim(TokenKind::kw_vec_ref, Vec, Int, E);
  }

  if (Tok.is(TokenKind::log_and)) {
    advance();
    
    Expr *E1 = parseExpr();
    Expr *E2 = parseExpr();
    
    if (!consume(TokenKind::r_paren))
      return ErrorHandler();
    
    return new Prim(TokenKind::kw_cond_if, E1, new Prim(TokenKind::kw_cond_if, E2, new Bool("#t"), new Bool("#f")), new Bool("#f"));
  }

  if (Tok.is(TokenKind::log_or)) {
    advance();
    
    Expr *E1 = parseExpr();
    Expr *E2 = parseExpr();
    
    if (!consume(TokenKind::r_paren))
      return ErrorHandler();
    
    return new Prim(TokenKind::kw_cond_if, E1, new Bool("#t"), new Prim(TokenKind::kw_cond_if, E2, new Bool("#t"), new Bool("#f")));
  }

  if (Tok.isOneOf(TokenKind::plus, TokenKind::cmp_equal, TokenKind::cmp_lt, TokenKind::cmp_lte, TokenKind::cmp_gt,TokenKind::cmp_gte)) {
    auto kind = Tok.getKind();
    advance();
    Expr *E1 = parseExpr();
    Expr *E2 = parseExpr();
    if (!consume(TokenKind::r_paren))
      return ErrorHandler();
    return new Prim(kind, E1, E2);
  }

  if (Tok.is(TokenKind::log_not)) {
    advance();
    Expr *E1 = parseExpr();
    if (!consume(TokenKind::r_paren))
      return ErrorHandler();
    return new Prim(TokenKind::log_not, E1);
  }

  if (Tok.is(TokenKind::read)) {
    advance();
    if (!consume(TokenKind::r_paren))
      return ErrorHandler();
    return new Prim(TokenKind::read);
  }

  if (Tok.is(TokenKind::minus)) {
    advance();

    Expr *E1 = parseExpr();

    if (Tok.is(TokenKind::r_paren)) {
      advance();
      return new Prim(TokenKind::minus, E1);
    }

    Expr *E2 = parseExpr();
    if (!consume(TokenKind::r_paren))
      return ErrorHandler();
    return new Prim(TokenKind::minus, E1, E2);
  }

  return ErrorHandler();
}
