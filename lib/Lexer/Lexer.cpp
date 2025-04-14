#include "llracket/Lexer/Lexer.h"

namespace charinfo {
LLVM_READNONE inline static bool isWhitespace(char c) {
  return c == ' ' || c == '\t' || c == '\f' || c == '\v' || c == '\r' ||
         c == '\n';
}
LLVM_READNONE inline static bool isDigit(char c) {
  return c >= '0' && c <= '9';
}
LLVM_READNONE inline static bool isLetter(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

LLVM_READNONE inline static bool isAlphanumeric(char c) {
  return isLetter(c) || isDigit(c);
}

LLVM_READNONE inline static bool isAlphanumeric_(char c) {
  return isAlphanumeric(c) || c == '_';
}
} // namespace charinfo

void Lexer::next(Token &token) {
  while (*BufferPtr && charinfo::isWhitespace(*BufferPtr))
    ++BufferPtr;

  if (!*BufferPtr) {
    token.Kind = TokenKind::eof;
    return;
  }

  if (charinfo::isDigit(*BufferPtr)) {
    const char *End = BufferPtr + 1;
    while (charinfo::isDigit(*End))
      ++End;
    formToken(token, End, TokenKind::integer_literal);
    return;
  }
  if (charinfo::isLetter(*BufferPtr)) {
    const char *End = BufferPtr + 1;
    while (charinfo::isAlphanumeric_(*End))
      ++End;

    llvm::StringRef Text(BufferPtr, End - BufferPtr);
    if (Text == "read") {
      formToken(token, End, TokenKind::read);
      return;
    }
    if (Text == "let") {
      formToken(token, End, TokenKind::kw_let);
      return;
    }
    if (Text == "eq") {
      if (*End == '?') {
        formToken(token, ++End, TokenKind::cmp_equal);
        return;
      }
    }
    if (Text == "and") {
      formToken(token, End, TokenKind::log_and);
      return;
    }
    if (Text == "or") {
      formToken(token, End, TokenKind::log_or);
      return;
    }
    if (Text == "not") {
      formToken(token, End, TokenKind::log_not);
      return;
    }
    if (Text == "if") {
      formToken(token, End, TokenKind::kw_cond_if);
      return;
    }
    if (Text == "begin") {
      formToken(token, End, TokenKind::kw_begin);
      return;
    }
    if (Text == "void") {
      formToken(token, End, TokenKind::kw_type_void);
      return;
    }
    if (Text == "set") {
      if (*End == '!') {
        formToken(token, ++End, TokenKind::kw_set);
        return;
      }
    }
    if (Text == "while") {
      formToken(token, End, TokenKind::kw_loop_while);
      return;
    }
    if (Text == "vector") {
      const char *OldEnd = End;
      if (*End == '-') {
        ++End;
        while (charinfo::isAlphanumeric_(*End))
          ++End;
        llvm::StringRef NewText(BufferPtr, End - BufferPtr);
        if (NewText == "vector-length") {
          formToken(token, End, TokenKind::kw_vec_len);
          return;
        }
        if (NewText == "vector-ref") {
          formToken(token, End, TokenKind::kw_vec_ref);
          return;
        }
        if (NewText == "vector-set") {
          if (*End == '!') {
            formToken(token, ++End, TokenKind::kw_vec_set);
            return;
          }
        }
      }
      End = OldEnd;
      formToken(token, End, TokenKind::kw_vec_init);
      return;
    }
    formToken(token, End, TokenKind::var);
    return;
  }

  if (*BufferPtr == '#') {
    const char *End = BufferPtr + 1;
    if (*End == 'f' || *End == 't') {
      formToken(token, ++End, TokenKind::boolean_literal);
      return;
    }
    Diags.report(getLoc(), diag::err_unknown_token, *BufferPtr);
    formToken(token, End, TokenKind::unknown);
    return;
  }

  if (*BufferPtr == '<') {
    const char *End = BufferPtr + 1;
    if (*End == '=') {
      formToken(token, ++End, TokenKind::cmp_lte);
      return;
    }
    formToken(token, End, TokenKind::cmp_lt);
    return;
  }

  if (*BufferPtr == '>') {
    const char *End = BufferPtr + 1;
    if (*End == '=') {
      formToken(token, ++End, TokenKind::cmp_gte);
      return;
    }
    formToken(token, End, TokenKind::cmp_gt);
    return;
  }

  switch (*BufferPtr) {
#define CASE(ch, tok)                                                          \
  case ch:                                                                     \
    formToken(token, BufferPtr + 1, TokenKind::tok);                           \
    break;

    CASE('+', plus);
    CASE('-', minus);
    CASE('(', l_paren);
    CASE(')', r_paren);
    CASE('[', l_sqparen);
    CASE(']', r_sqparen);
#undef CASE

  default:
    Diags.report(getLoc(), diag::err_unknown_token, *BufferPtr);
    formToken(token, BufferPtr + 1, TokenKind::unknown);
    break;
  }
  return;
}

void Lexer::formToken(Token &Tok, const char *TokEnd, TokenKind Kind) {
  Tok.Kind = Kind;
  Tok.Text = StringRef(BufferPtr, TokEnd - BufferPtr);
  BufferPtr = TokEnd;
}
