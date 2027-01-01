// Copyright (C) Gaijin Games KFT.  All rights reserved.

#include "test_helpers.h"
#include <catch2/catch_test_macros.hpp>
#include <ioSys/dag_dataBlockCommentsDef.h>
#include <ioSys/dag_memIo.h>
#include <util/dag_string.h>

// Comment placement terms used below:
// - end-of-line comment: comment after code at the end of a line, e.g. `x:i=1 // note` or `} /* note */`.
// - own-line comment: comment occupying its own line.
// - leading comment: own-line comment immediately before a param or block.
// - end-of-file comment: own-line comment after the last top-level param or block, at EOF.

// Comment style terms used below:
// - CPP-style comment: `// ...`
// - C-style comment: `/* ... */`

// Comment storage terms used below:
// - comment param: comment stored as a TYPE_STRING param in the parent DataBlock's param list.
// - comment block: comment stored as a child DataBlock in the parent's block list, holding the comment text in a TYPE_STRING param.

namespace
{
// RAII guard that sets DataBlock::parseCommentsAsParams and restores it on scope exit.
struct ParseCommentsAsParamsGuard
{
  bool saved = DataBlock::parseCommentsAsParams;
  explicit ParseCommentsAsParamsGuard(const bool v) { DataBlock::parseCommentsAsParams = v; }
  ParseCommentsAsParamsGuard(const ParseCommentsAsParamsGuard &) = delete;
  ParseCommentsAsParamsGuard &operator=(const ParseCommentsAsParamsGuard &) = delete;
  ParseCommentsAsParamsGuard(ParseCommentsAsParamsGuard &&) = delete;
  ParseCommentsAsParamsGuard &operator=(ParseCommentsAsParamsGuard &&) = delete;
  ~ParseCommentsAsParamsGuard() { DataBlock::parseCommentsAsParams = saved; }
};

// Loads BLK text using the active parse settings.
DataBlock load_blk(const char *text)
{
  DataBlock blk;
  CHECK(blk.loadText(text, static_cast<int>(strlen(text)), "comments.blk"));
  return blk;
}

// Serializes a DataBlock as normal text output.
String format_blk(const DataBlock &blk)
{
  DynamicMemGeneralSaveCB cwr(tmpmem, 0, 1024);
  CHECK(blk.saveToTextStream(cwr));
  return String::mk_str(reinterpret_cast<const char *>(cwr.data()), static_cast<int>(cwr.size()));
}

// Loads BLK text using the active parse settings and returns normal text output.
String format_blk_from_text(const char *text) { return format_blk(load_blk(text)); }

// Serializes a DataBlock as compact text output.
String format_blk_compact(const DataBlock &blk)
{
  DynamicMemGeneralSaveCB cwr(tmpmem, 0, 1024);
  CHECK(blk.saveToTextStreamCompact(cwr));
  return String::mk_str(reinterpret_cast<const char *>(cwr.data()), static_cast<int>(cwr.size()));
}

// Loads BLK text using the active parse settings and returns compact text output.
String format_blk_compact_from_text(const char *text) { return format_blk_compact(load_blk(text)); }

// Saves a DataBlock to binary, reloads it, and returns the resulting tree.
DataBlock binary_roundtrip(const DataBlock &src)
{
  DynamicMemGeneralSaveCB bin(tmpmem, 0, 1024);
  CHECK(src.saveToStream(bin));

  InPlaceMemLoadCB crd(bin.data(), static_cast<int>(bin.size()));
  DataBlock dst;
  CHECK(dst.loadFromStream(crd, "comments.bin"));
  return dst;
}

// Loads BLK text using the active parse settings, roundtrips through binary, and returns normal text output.
String format_blk_after_binary_roundtrip(const char *text)
{
  const DataBlock dst = binary_roundtrip(load_blk(text));
  return format_blk(dst);
}

bool is_comment_name(const char *name) { return name && CHECK_COMMENT_PREFIX(name); }
bool is_own_line_comment_name(const char *name) { return is_comment_name(name) && IS_COMMENT_PRE(name); }
bool is_end_of_line_comment_name(const char *name) { return is_comment_name(name) && IS_COMMENT_POST(name); }
bool is_cpp_style_comment_name(const char *name) { return is_comment_name(name) && IS_COMMENT_CPP(name); }
bool is_c_style_comment_name(const char *name) { return is_comment_name(name) && IS_COMMENT_C(name); }

enum class CommentPlacement : uint8_t
{
  EndOfLine,
  OwnLine,
};

enum class CommentStyle : uint8_t
{
  Cpp,
  C,
};

// Checks a comment param's placement, style, and text against the DataBlock tree.
void check_comment_param(const DataBlock &blk, const int idx, const CommentPlacement placement, const CommentStyle style,
  const char *text)
{
  const char *name = blk.getParamName(idx);
  CHECK(is_comment_name(name));
  if (placement == CommentPlacement::EndOfLine)
    CHECK(is_end_of_line_comment_name(name));
  else
    CHECK(is_own_line_comment_name(name));
  if (style == CommentStyle::Cpp)
    CHECK(is_cpp_style_comment_name(name));
  else
    CHECK(is_c_style_comment_name(name));
  const char *body = blk.getStr(idx);
  CHECK(body != nullptr);
  if (body)
    CHECK(strstr(body, text) != nullptr);
}

// Checks a comment block's placement, style, and text against the DataBlock tree.
void check_comment_block(const DataBlock &blk, const int idx, const CommentPlacement placement, const CommentStyle style,
  const char *text)
{
  const DataBlock &comment = *blk.getBlock(idx);
  const char *name = comment.getBlockName();
  CHECK(is_comment_name(name));
  if (placement == CommentPlacement::EndOfLine)
    CHECK(is_end_of_line_comment_name(name));
  else
    CHECK(is_own_line_comment_name(name));
  if (style == CommentStyle::Cpp)
    CHECK(is_cpp_style_comment_name(name));
  else
    CHECK(is_c_style_comment_name(name));
  const char *body = comment.getStr(0);
  CHECK(body != nullptr);
  if (body)
    CHECK(strstr(body, text) != nullptr);
}
} // namespace

TEST_CASE("DataBlock preserves comments at end of file", "[datablock][comments]")
{
  ParseCommentsAsParamsGuard guard(true);

  // BLK input:
  //   item:i=1
  //   // first
  //   // second
  const DataBlock blk = load_blk("item:i=1\n// first\n// second\n");
  REQUIRE(blk.paramCount() == 1);
  CHECK(strcmp(blk.getParamName(0), "item") == 0);
  REQUIRE(blk.blockCount() == 2);
  check_comment_block(blk, 0, CommentPlacement::OwnLine, CommentStyle::Cpp, "first");
  check_comment_block(blk, 1, CommentPlacement::OwnLine, CommentStyle::Cpp, "second");
}

TEST_CASE("DataBlock keeps end-of-line comment on block closing-brace line", "[datablock][comments]")
{
  ParseCommentsAsParamsGuard guard(true);

  // BLK input:
  //   a{
  //     x:i=1
  //   } // end-of-line note
  //   p:i=2
  const char *text = "a{\n  x:i=1\n} // end-of-line note\np:i=2\n";
  const DataBlock blk = load_blk(text);
  REQUIRE(blk.blockCount() == 2);
  CHECK(strcmp(blk.getBlock(0)->getBlockName(), "a") == 0);
  check_comment_block(blk, 1, CommentPlacement::EndOfLine, CommentStyle::Cpp, "end-of-line note");
  CHECK(format_blk(blk).find("} // end-of-line note") != nullptr);
}

TEST_CASE("DataBlock keeps end-of-line C-style comment on block closing-brace line", "[datablock][comments]")
{
  ParseCommentsAsParamsGuard guard(true);

  // BLK input:
  //   a{
  //     x:i=1
  //   } /* end-of-line note */
  //   p:i=2
  const char *text = "a{\n  x:i=1\n} /* end-of-line note */\np:i=2\n";
  const DataBlock blk = load_blk(text);
  REQUIRE(blk.blockCount() == 2);
  CHECK(strcmp(blk.getBlock(0)->getBlockName(), "a") == 0);
  check_comment_block(blk, 1, CommentPlacement::EndOfLine, CommentStyle::C, "end-of-line note");
  CHECK(format_blk(blk).find("} /* end-of-line note */") != nullptr);
}

TEST_CASE("DataBlock keeps end-of-line comment on empty block line", "[datablock][comments]")
{
  ParseCommentsAsParamsGuard guard(true);

  // BLK input:
  //   a{} // end-of-line note empty
  const char *text = "a{} // end-of-line note empty\n";
  const DataBlock blk = load_blk(text);
  REQUIRE(blk.blockCount() == 2);
  CHECK(strcmp(blk.getBlock(0)->getBlockName(), "a") == 0);
  check_comment_block(blk, 1, CommentPlacement::EndOfLine, CommentStyle::Cpp, "end-of-line note empty");
  CHECK(format_blk(blk).find("a{} // end-of-line note empty") != nullptr);
}

TEST_CASE("DataBlock keeps end-of-line comments on consecutive blocks", "[datablock][comments]")
{
  ParseCommentsAsParamsGuard guard(true);

  // BLK input:
  //   a{
  //     x:i=1
  //   } // one
  //   b{
  //     x:i=2
  //   } // two
  const char *text = "a{\n  x:i=1\n} // one\nb{\n  x:i=2\n} // two\n";
  const DataBlock blk = load_blk(text);
  REQUIRE(blk.blockCount() == 4);
  CHECK(strcmp(blk.getBlock(0)->getBlockName(), "a") == 0);
  check_comment_block(blk, 1, CommentPlacement::EndOfLine, CommentStyle::Cpp, "one");
  CHECK(strcmp(blk.getBlock(2)->getBlockName(), "b") == 0);
  check_comment_block(blk, 3, CommentPlacement::EndOfLine, CommentStyle::Cpp, "two");
  const String out = format_blk(blk);
  CHECK(out.find("} // one") != nullptr);
  CHECK(out.find("} // two") != nullptr);
}

TEST_CASE("DataBlock keeps own-line comment after multiline string before next block", "[datablock][comments]")
{
  ParseCommentsAsParamsGuard guard(true);

  // BLK input:
  //   s{
  //     a:t="""
  //   hello
  //   """
  //     b:t="""
  //   world
  //   """
  //
  //     // own-line comment
  //     params{
  //       x:i=1
  //     }
  //   }
  const DataBlock blk =
    load_blk("s{\n  a:t=\"\"\"\nhello\n\"\"\"\n  b:t=\"\"\"\nworld\n\"\"\"\n\n  // own-line comment\n  params{\n    x:i=1\n  }\n}\n");
  REQUIRE(blk.blockCount() == 1);
  const DataBlock &s = *blk.getBlock(0);
  REQUIRE(s.paramCount() == 2);
  CHECK(strcmp(s.getParamName(0), "a") == 0);
  CHECK(strcmp(s.getParamName(1), "b") == 0);
  REQUIRE(s.blockCount() == 2);
  check_comment_block(s, 0, CommentPlacement::OwnLine, CommentStyle::Cpp, "own-line comment");
  CHECK(strcmp(s.getBlock(1)->getBlockName(), "params") == 0);
}

TEST_CASE("DataBlock attaches end-of-line comment to multiline string param", "[datablock][comments]")
{
  ParseCommentsAsParamsGuard guard(true);

  // BLK input:
  //   s{
  //     a:t="""
  //   hello
  //   """ // end-of-line note a
  //     b:i=1
  //   }
  const DataBlock blk = load_blk("s{\n  a:t=\"\"\"\nhello\n\"\"\" // end-of-line note a\n  b:i=1\n}\n");
  REQUIRE(blk.blockCount() == 1);
  const DataBlock &s = *blk.getBlock(0);
  REQUIRE(s.paramCount() == 3);
  CHECK(strcmp(s.getParamName(0), "a") == 0);
  check_comment_param(s, 1, CommentPlacement::EndOfLine, CommentStyle::Cpp, "end-of-line note a");
  CHECK(strcmp(s.getParamName(2), "b") == 0);
}

TEST_CASE("DataBlock keeps own-line comment before closing brace after multiline string", "[datablock][comments]")
{
  ParseCommentsAsParamsGuard guard(true);

  // BLK input:
  //   s{
  //     a:t="""
  //   hello
  //   """
  //     // before close
  //   }
  const DataBlock blk = load_blk("s{\n  a:t=\"\"\"\nhello\n\"\"\"\n  // before close\n}\n");
  REQUIRE(blk.blockCount() == 1);
  const DataBlock &s = *blk.getBlock(0);
  REQUIRE(s.paramCount() == 1);
  CHECK(strcmp(s.getParamName(0), "a") == 0);
  REQUIRE(s.blockCount() == 1);
  check_comment_block(s, 0, CommentPlacement::OwnLine, CommentStyle::Cpp, "before close");
}

// Roundtrip in this test: load input -> save text -> reload saved text -> save text again.
// The first save turns the triple-quoted strings into single-line quoted params; both comments
// must stay in place and the second save must match the first.
TEST_CASE("DataBlock preserves comments around multiline strings across text roundtrip", "[datablock][comments]")
{
  ParseCommentsAsParamsGuard guard(true);

  // BLK input:
  //   s{
  //     a:t="""
  //   hello
  //   """
  //     // own-line comment
  //     b:t="""
  //   world
  //   """ // end-of-line note b
  //   }
  const String first = format_blk_from_text(
    "s{\n  a:t=\"\"\"\nhello\n\"\"\"\n  // own-line comment\n  b:t=\"\"\"\nworld\n\"\"\" // end-of-line note b\n}\n");
  CHECK(first.find("a:t=\"hello\"") != nullptr);
  CHECK(first.find("// own-line comment") != nullptr);
  CHECK(first.find("b:t=\"world\" // end-of-line note b") != nullptr);
  const DataBlock reparsed = load_blk(first.c_str());
  REQUIRE(reparsed.blockCount() == 1);
  const DataBlock &s = *reparsed.getBlock(0);
  REQUIRE(s.paramCount() == 4);
  CHECK(strcmp(s.getParamName(0), "a") == 0);
  check_comment_param(s, 1, CommentPlacement::OwnLine, CommentStyle::Cpp, "own-line comment");
  CHECK(strcmp(s.getParamName(2), "b") == 0);
  check_comment_param(s, 3, CommentPlacement::EndOfLine, CommentStyle::Cpp, "end-of-line note b");
  const String second = format_blk_from_text(first.c_str());
  CHECK(first == second);
}

TEST_CASE("DataBlock does not separate own-line comment at end of param block with blank line", "[datablock][comments]")
{
  ParseCommentsAsParamsGuard guard(true);

  // BLK input:
  //   a{
  //     x:i=1
  //     y:i=2
  //     // before close
  //   }
  const String out = format_blk_from_text("a{\n  x:i=1\n  y:i=2\n  // before close\n}\n");
  CHECK(out.find("y:i=2\r\n  // before close\r\n}") != nullptr);
}

TEST_CASE("DataBlock does not separate own-line comment at end of child block with blank line", "[datablock][comments]")
{
  ParseCommentsAsParamsGuard guard(true);

  // BLK input:
  //   root{
  //     child{
  //       x:i=1
  //     }
  //     // after child
  //   }
  const String out = format_blk_from_text("root{\n  child{\n    x:i=1\n  }\n  // after child\n}\n");
  CHECK(out.find("  }\r\n  // after child\r\n}") != nullptr);
}

TEST_CASE("DataBlock keeps leading comment grouped with following root block", "[datablock][comments]")
{
  ParseCommentsAsParamsGuard guard(true);

  // BLK input:
  //   p:i=1
  //   // before a
  //   a{
  //     x:i=2
  //   }
  const char *text = "p:i=1\n// before a\na{\n  x:i=2\n}\n";
  const DataBlock blk = load_blk(text);
  REQUIRE(blk.blockCount() == 2);
  check_comment_block(blk, 0, CommentPlacement::OwnLine, CommentStyle::Cpp, "before a");
  CHECK(strcmp(blk.getBlock(1)->getBlockName(), "a") == 0);
  CHECK(format_blk(blk).find("p:i=1\r\n\r\n// before a\r\na{") != nullptr);
}

TEST_CASE("DataBlock keeps own-line comment between blocks grouped with following block", "[datablock][comments]")
{
  ParseCommentsAsParamsGuard guard(true);

  // BLK input:
  //   a{
  //     x:i=1
  //   }
  //   // before b
  //   b{
  //     y:i=2
  //   }
  const char *text = "a{\n  x:i=1\n}\n// before b\nb{\n  y:i=2\n}\n";
  const DataBlock blk = load_blk(text);
  REQUIRE(blk.blockCount() == 3);
  CHECK(strcmp(blk.getBlock(0)->getBlockName(), "a") == 0);
  check_comment_block(blk, 1, CommentPlacement::OwnLine, CommentStyle::Cpp, "before b");
  CHECK(strcmp(blk.getBlock(2)->getBlockName(), "b") == 0);
  CHECK(format_blk(blk).find("}\r\n\r\n// before b\r\nb{") != nullptr);
}

// The own-line comment must be stored as COMMENT_PRE_CPP, not as a second COMMENT_POST_CPP.
TEST_CASE("DataBlock keeps own-line comment after end-of-line comment (LF)", "[datablock][comments]")
{
  ParseCommentsAsParamsGuard guard(true);

  // BLK input (LF line endings):
  //   g{
  //     x:i=1 // end-of-line note x
  //     // own-line note after x
  //     y:i=2
  //   }
  const DataBlock blk = load_blk("g{\n  x:i=1 // end-of-line note x\n  // own-line note after x\n  y:i=2\n}\n");
  REQUIRE(blk.blockCount() == 1);
  const DataBlock &g = *blk.getBlock(0);
  REQUIRE(g.paramCount() == 4);
  CHECK(strcmp(g.getParamName(0), "x") == 0);
  check_comment_param(g, 1, CommentPlacement::EndOfLine, CommentStyle::Cpp, "end-of-line note x");
  check_comment_param(g, 2, CommentPlacement::OwnLine, CommentStyle::Cpp, "own-line note after x");
  CHECK(strcmp(g.getParamName(3), "y") == 0);
}

// The own-line comment must be stored as COMMENT_PRE_CPP, not as a second COMMENT_POST_CPP.
TEST_CASE("DataBlock keeps own-line comment after end-of-line comment (CRLF)", "[datablock][comments]")
{
  ParseCommentsAsParamsGuard guard(true);

  // BLK input (CRLF line endings):
  //   g{
  //     x:i=1 // end-of-line note x
  //     // own-line note after x
  //     y:i=2
  //   }
  const DataBlock blk = load_blk("g{\r\n  x:i=1 // end-of-line note x\r\n  // own-line note after x\r\n  y:i=2\r\n}\r\n");
  REQUIRE(blk.blockCount() == 1);
  const DataBlock &g = *blk.getBlock(0);
  REQUIRE(g.paramCount() == 4);
  check_comment_param(g, 1, CommentPlacement::EndOfLine, CommentStyle::Cpp, "end-of-line note x");
  check_comment_param(g, 2, CommentPlacement::OwnLine, CommentStyle::Cpp, "own-line note after x");
  CHECK(strcmp(g.getParamName(3), "y") == 0);
}

// Checks the end-of-line C-style comment is COMMENT_POST_CPP and the following own-line comment is COMMENT_PRE_CPP.
TEST_CASE("DataBlock keeps own-line comment after end-of-line C-style comment", "[datablock][comments]")
{
  ParseCommentsAsParamsGuard guard(true);

  // BLK input:
  //   a{
  //     x:i=1
  //   } // end-of-line note a
  //   // own-line note after a
  //   b{
  //     y:i=2
  //   }
  const DataBlock blk = load_blk("a{\n  x:i=1\n} // end-of-line note a\n// own-line note after a\nb{\n  y:i=2\n}\n");
  REQUIRE(blk.blockCount() == 4);
  CHECK(strcmp(blk.getBlock(0)->getBlockName(), "a") == 0);
  check_comment_block(blk, 1, CommentPlacement::EndOfLine, CommentStyle::Cpp, "end-of-line note a");
  check_comment_block(blk, 2, CommentPlacement::OwnLine, CommentStyle::Cpp, "own-line note after a");
  CHECK(strcmp(blk.getBlock(3)->getBlockName(), "b") == 0);
}

TEST_CASE("DataBlock preserves comments at EOF without final newline", "[datablock][comments]")
{
  ParseCommentsAsParamsGuard guard(true);

  // BLK inputs (no final newline):
  //   // eof no newline
  //
  //   x:i=1 // eof end-of-line note
  CHECK(format_blk_from_text("// eof no newline") == "// eof no newline\r\n");
  CHECK(format_blk_from_text("x:i=1 // eof end-of-line note") == "x:i=1 // eof end-of-line note\r\n");
}

TEST_CASE("DataBlock preserves comments in compact text output", "[datablock][comments]")
{
  ParseCommentsAsParamsGuard guard(true);

  // BLK input:
  //   a{
  //     x:i=1
  //   } // end-of-line note
  //   b{
  //     y:i=2
  //     // own-line note
  //   }
  //   // eof
  const char *text = "a{\n  x:i=1\n} // end-of-line note\nb{\n  y:i=2\n  // tail\n}\n// eof\n";
  CHECK(format_blk_compact_from_text(text) == "a{x:i=1;} // end-of-line note\nb{\ny:i=2\n// tail\n}\n// eof\n");
}

// Roundtrip in this test: load text -> save binary -> reload binary -> save text.
// The resulting text must match a direct text save, with end-of-line and own-line comments intact.
TEST_CASE("DataBlock preserves comment entries across binary roundtrip", "[datablock][comments]")
{
  ParseCommentsAsParamsGuard guard(true);

  // BLK input:
  //   a{
  //     x:i=1 // tx
  //   } // ta
  //   // pre b
  //   b{
  //     y:i=2
  //   }
  const char *text = "a{\n  x:i=1 // tx\n} // ta\n// pre b\nb{\n  y:i=2\n}\n";
  const DataBlock src = load_blk(text);
  const DataBlock dst = binary_roundtrip(src);
  CHECK(src == dst);
  REQUIRE(dst.blockCount() == 4);
  CHECK(strcmp(dst.getBlock(0)->getBlockName(), "a") == 0);
  check_comment_block(dst, 1, CommentPlacement::EndOfLine, CommentStyle::Cpp, "ta");
  check_comment_block(dst, 2, CommentPlacement::OwnLine, CommentStyle::Cpp, "pre b");
  CHECK(strcmp(dst.getBlock(3)->getBlockName(), "b") == 0);
  CHECK(format_blk_after_binary_roundtrip(text) == format_blk(src));
}

TEST_CASE("DataBlock leaves formatted output unchanged when saved again", "[datablock][comments]")
{
  ParseCommentsAsParamsGuard guard(true);

  // BLK inputs:
  //   g{
  //     x:i=1 // end-of-line note x
  //     // own-line note after x
  //     y:i=2
  //   }
  //
  //   p:i=1
  //   // before a
  //   a{
  //     x:i=2
  //   }
  //
  //   a{
  //     x:i=1
  //   }
  //   // before b
  //   b{
  //     y:i=2
  //   }
  //
  //   c{
  //     x:i=3
  //   }
  //   // end-of-line note
  //
  //   // only comment
  const char *inputs[] = {
    "g{\n  x:i=1 // end-of-line note x\n  // own-line note after x\n  y:i=2\n}\n",
    "p:i=1\n// before a\na{\n  x:i=2\n}\n",
    "a{\n  x:i=1\n}\n// before b\nb{\n  y:i=2\n}\n",
    "c{\n  x:i=3\n}\n// end-of-line note\n",
    "// only comment\n",
  };
  for (const char *text : inputs)
  {
    INFO(text);
    const String first = format_blk_from_text(text);
    CHECK(format_blk_from_text(first.c_str()) == first);
  }
}

TEST_CASE("DataBlock keeps own-line comments separate and ordered after a end-of-line comment", "[datablock][comments]")
{
  ParseCommentsAsParamsGuard guard(true);

  // BLK input:
  //   g{
  //     x:i=1 // end-of-line note x
  //     // own-line note 1
  //     // own-line note 2
  //     y:i=2
  //   }
  const DataBlock blk = load_blk("g{\n  x:i=1 // end-of-line note x\n  // own-line note 1\n  // own-line note 2\n  y:i=2\n}\n");
  REQUIRE(blk.blockCount() == 1);
  const DataBlock &g = *blk.getBlock(0);
  REQUIRE(g.paramCount() == 5);
  CHECK(strcmp(g.getParamName(0), "x") == 0);
  check_comment_param(g, 1, CommentPlacement::EndOfLine, CommentStyle::Cpp, "end-of-line note x");
  check_comment_param(g, 2, CommentPlacement::OwnLine, CommentStyle::Cpp, "own-line note 1");
  check_comment_param(g, 3, CommentPlacement::OwnLine, CommentStyle::Cpp, "own-line note 2");
  CHECK(strcmp(g.getParamName(4), "y") == 0);
  CHECK(format_blk(blk) == "g{\r\n  x:i=1 // end-of-line note x\r\n  // own-line note 1\r\n  // own-line note 2\r\n  y:i=2\r\n}\r\n");
}

TEST_CASE("DataBlock keeps multiple leading comments grouped with the following block", "[datablock][comments]")
{
  ParseCommentsAsParamsGuard guard(true);

  // BLK input:
  //   p:i=1
  //   // comment 1
  //   // comment 2
  //   a{
  //     x:i=2
  //   }
  const char *text = "p:i=1\n// comment 1\n// comment 2\na{\n  x:i=2\n}\n";
  const DataBlock blk = load_blk(text);
  REQUIRE(blk.blockCount() == 3);
  check_comment_block(blk, 0, CommentPlacement::OwnLine, CommentStyle::Cpp, "comment 1");
  check_comment_block(blk, 1, CommentPlacement::OwnLine, CommentStyle::Cpp, "comment 2");
  CHECK(strcmp(blk.getBlock(2)->getBlockName(), "a") == 0);
  CHECK(format_blk(blk) == "p:i=1\r\n\r\n// comment 1\r\n// comment 2\r\na{\r\n  x:i=2\r\n}\r\n");
}

TEST_CASE("DataBlock keeps multiple own-line comments at end of block", "[datablock][comments]")
{
  ParseCommentsAsParamsGuard guard(true);

  // BLK input:
  //   a{
  //     x:i=1
  //     // own-line note 1
  //     // own-line note 2
  //   }
  const DataBlock blk = load_blk("a{\n  x:i=1\n  // own-line note 1\n  // own-line note 2\n}\n");
  REQUIRE(blk.blockCount() == 1);
  const DataBlock &a = *blk.getBlock(0);
  REQUIRE(a.paramCount() == 1);
  REQUIRE(a.blockCount() == 2);
  check_comment_block(a, 0, CommentPlacement::OwnLine, CommentStyle::Cpp, "own-line note 1");
  check_comment_block(a, 1, CommentPlacement::OwnLine, CommentStyle::Cpp, "own-line note 2");
  CHECK(format_blk(blk) == "a{\r\n  x:i=1\r\n  // own-line note 1\r\n  // own-line note 2\r\n}\r\n");
}

TEST_CASE("DataBlock keeps end-of-line C-style comment and following own-line comment attached", "[datablock][comments]")
{
  ParseCommentsAsParamsGuard guard(true);

  // BLK input:
  //   g{
  //     x:i=1 /* end-of-line note c */
  //     // own-line note after c
  //     y:i=2
  //   }
  const char *text = "g{\n  x:i=1 /* end-of-line note c */\n  // own-line note after c\n  y:i=2\n}\n";
  const DataBlock blk = load_blk(text);
  REQUIRE(blk.blockCount() == 1);
  const DataBlock &g = *blk.getBlock(0);
  REQUIRE(g.paramCount() == 4);
  check_comment_param(g, 1, CommentPlacement::EndOfLine, CommentStyle::C, "end-of-line note c");
  check_comment_param(g, 2, CommentPlacement::OwnLine, CommentStyle::Cpp, "own-line note after c");
  CHECK(format_blk(blk) == "g{\r\n  x:i=1 /* end-of-line note c */\r\n  // own-line note after c\r\n  y:i=2\r\n}\r\n");
}

TEST_CASE("DataBlock keeps multiline C-style comment before following own-line comment", "[datablock][comments]")
{
  ParseCommentsAsParamsGuard guard(true);

  // BLK input:
  //   g{
  //     x:i=1 /* multi
  //     line */
  //     // own-line note after multiline
  //     y:i=2
  //   }
  const DataBlock blk = load_blk("g{\n  x:i=1 /* multi\n  line */\n  // own-line note after multiline\n  y:i=2\n}\n");
  REQUIRE(blk.blockCount() == 1);
  const DataBlock &g = *blk.getBlock(0);
  REQUIRE(g.paramCount() == 4);
  CHECK(strcmp(g.getParamName(0), "x") == 0);
  check_comment_param(g, 1, CommentPlacement::EndOfLine, CommentStyle::C, "multi");
  check_comment_param(g, 2, CommentPlacement::OwnLine, CommentStyle::Cpp, "own-line note after multiline");
  CHECK(strcmp(g.getParamName(3), "y") == 0);
}

TEST_CASE("DataBlock keeps own-line C-style comment at end of block", "[datablock][comments]")
{
  ParseCommentsAsParamsGuard guard(true);

  // BLK input:
  //   a{
  //     x:i=1
  //     /* tail */
  //   }
  const DataBlock blk = load_blk("a{\n  x:i=1\n  /* tail */\n}\n");
  REQUIRE(blk.blockCount() == 1);
  const DataBlock &a = *blk.getBlock(0);
  REQUIRE(a.blockCount() == 1);
  check_comment_block(a, 0, CommentPlacement::OwnLine, CommentStyle::C, "tail");
  CHECK(format_blk(blk) == "a{\r\n  x:i=1\r\n  /* tail */\r\n}\r\n");
}

TEST_CASE("DataBlock preserves nested C-style comments", "[datablock][comments]")
{
  ParseCommentsAsParamsGuard guard(true);

  // BLK input:
  //   a{
  //     /* outer /* inner */ still outer */
  //     x:i=1
  //     /* level1 /* level2 /* level3 */ back2 */ back1 */
  //     y:i=2
  //     /* end /* nested end */ done */
  //   }
  const DataBlock blk =
    load_blk("a{\n  /* outer /* inner */ still outer */\n  x:i=1\n  /* level1 /* level2 /* level3 */ back2 */ back1 */\n  y:i=2\n"
             "  /* end /* nested end */ done */\n}\n");
  REQUIRE(blk.blockCount() == 1);
  const DataBlock &a = *blk.getBlock(0);
  REQUIRE(a.paramCount() == 4);
  check_comment_param(a, 0, CommentPlacement::OwnLine, CommentStyle::C, "outer /* inner */ still outer");
  CHECK(strcmp(a.getParamName(1), "x") == 0);
  check_comment_param(a, 2, CommentPlacement::OwnLine, CommentStyle::C, "level1 /* level2 /* level3 */ back2 */ back1");
  CHECK(strcmp(a.getParamName(3), "y") == 0);
  REQUIRE(a.blockCount() == 1);
  check_comment_block(a, 0, CommentPlacement::OwnLine, CommentStyle::C, "end /* nested end */ done");
  CHECK(format_blk(blk) ==
        "a{\r\n  /* outer /* inner */ still outer */\r\n  x:i=1\r\n"
        "  /* level1 /* level2 /* level3 */ back2 */ back1 */\r\n  y:i=2\r\n  /* end /* nested end */ done */\r\n}\r\n");
}

TEST_CASE("DataBlock does not separate own-line comment at root EOF from final block", "[datablock][comments]")
{
  ParseCommentsAsParamsGuard guard(true);

  // BLK inputs:
  //   c{
  //     x:i=3
  //   }
  //   // own-line note at eof
  //
  //   a{
  //     x:i=1
  //   } // end-of-line note at eof
  const DataBlock ownLine = load_blk("c{\n  x:i=3\n}\n// own-line note at eof\n");
  REQUIRE(ownLine.blockCount() == 2);
  CHECK(strcmp(ownLine.getBlock(0)->getBlockName(), "c") == 0);
  check_comment_block(ownLine, 1, CommentPlacement::OwnLine, CommentStyle::Cpp, "own-line note at eof");
  CHECK(format_blk(ownLine) == "c{\r\n  x:i=3\r\n}\r\n// own-line note at eof\r\n");

  const DataBlock endOfLine = load_blk("a{\n  x:i=1\n} // end-of-line note at eof\n");
  REQUIRE(endOfLine.blockCount() == 2);
  CHECK(strcmp(endOfLine.getBlock(0)->getBlockName(), "a") == 0);
  check_comment_block(endOfLine, 1, CommentPlacement::EndOfLine, CommentStyle::Cpp, "end-of-line note at eof");
  CHECK(format_blk(endOfLine) == "a{\r\n  x:i=1\r\n} // end-of-line note at eof\r\n");
}

TEST_CASE("DataBlock separates empty block from following block and comment group", "[datablock][comments]")
{
  ParseCommentsAsParamsGuard guard(true);

  // BLK inputs:
  //   a{}
  //   // before b
  //   b{
  //     x:i=1
  //   }
  //
  //   a{}
  //   b{
  //     x:i=1
  //   }
  //
  //   a{}
  //   // note at eof
  CHECK(format_blk_from_text("a{}\n// before b\nb{\n  x:i=1\n}\n") == "a{}\r\n\r\n// before b\r\nb{\r\n  x:i=1\r\n}\r\n");
  CHECK(format_blk_from_text("a{}\nb{\n  x:i=1\n}\n") == "a{}\r\n\r\nb{\r\n  x:i=1\r\n}\r\n");
  CHECK(format_blk_from_text("a{}\n// note at eof\n") == "a{}\r\n// note at eof\r\n");
}

TEST_CASE("DataBlock keeps end-of-line comment on nested block closing-brace line", "[datablock][comments]")
{
  ParseCommentsAsParamsGuard guard(true);

  // BLK input:
  //   root{
  //     inner{
  //       x:i=1
  //     } // end-of-line note after inner
  //   }
  const char *text = "root{\n  inner{\n    x:i=1\n  } // end-of-line note after inner\n}\n";
  const DataBlock blk = load_blk(text);
  REQUIRE(blk.blockCount() == 1);
  const DataBlock &root = *blk.getBlock(0);
  REQUIRE(root.blockCount() == 2);
  CHECK(strcmp(root.getBlock(0)->getBlockName(), "inner") == 0);
  check_comment_block(root, 1, CommentPlacement::EndOfLine, CommentStyle::Cpp, "end-of-line note after inner");
  CHECK(format_blk(blk) == "root{\r\n  inner{\r\n    x:i=1\r\n  } // end-of-line note after inner\r\n}\r\n");
}

TEST_CASE("DataBlock ignores comment markers inside strings and preserves empty or space-padded comments", "[datablock][comments]")
{
  ParseCommentsAsParamsGuard guard(true);

  // BLK input (last comment line ends with 3 spaces):
  //   g{
  //     s:t="// not a comment /* still string */"
  //     //
  //     /* */
  //     // comment with "quotes" and // slashes
  //     // comment ending with spaces
  //   }
  const char *text = "g{\n  s:t=\"// not a comment /* still string */\"\n  //\n  /* */\n"
                     "  // comment with \"quotes\" and // slashes\n  // comment ending with spaces   \n}\n";
  const DataBlock blk = load_blk(text);
  REQUIRE(blk.blockCount() == 1);
  const DataBlock &g = *blk.getBlock(0);
  REQUIRE(g.paramCount() == 1);
  CHECK(strcmp(g.getStr(0), "// not a comment /* still string */") == 0);
  REQUIRE(g.blockCount() == 4);
  check_comment_block(g, 0, CommentPlacement::OwnLine, CommentStyle::Cpp, "");
  check_comment_block(g, 1, CommentPlacement::OwnLine, CommentStyle::C, " ");
  check_comment_block(g, 2, CommentPlacement::OwnLine, CommentStyle::Cpp, "comment with \"quotes\" and // slashes");
  check_comment_block(g, 3, CommentPlacement::OwnLine, CommentStyle::Cpp, "comment ending with spaces   ");
  CHECK(format_blk(blk) == "g{\r\n  s:t=\"// not a comment /* still string */\"\r\n  //\r\n  /* */\r\n"
                           "  // comment with \"quotes\" and // slashes\r\n  // comment ending with spaces   \r\n}\r\n");
}

TEST_CASE("DataBlock preserves long comments", "[datablock][comments]")
{
  ParseCommentsAsParamsGuard guard(true);

  // BLK input:
  //   g{
  //     x:i=1
  //     // xxxxx... (300 'x' characters)
  //   }
  String comment("// ");
  for (int i = 0; i < 300; ++i)
    comment += 'x';
  const String text = String("g{\n  x:i=1\n  ") + comment + "\n}\n";
  const DataBlock blk = load_blk(text.c_str());
  REQUIRE(blk.blockCount() == 1);
  const DataBlock &g = *blk.getBlock(0);
  REQUIRE(g.blockCount() == 1);
  check_comment_block(g, 0, CommentPlacement::OwnLine, CommentStyle::Cpp, comment.c_str() + 2);
  CHECK(format_blk(blk).find(comment) != nullptr);
}

TEST_CASE("DataBlock writer omits comment entries when preservation is disabled", "[datablock][comments]")
{
  DataBlock blk;
  {
    ParseCommentsAsParamsGuard guard(true);
    // BLK input:
    //   a{
    //     x:i=1 // end-of-line note
    //     // own-line note
    //   }
    blk = load_blk("a{\n  x:i=1 // end-of-line note\n  // tail\n}\n");
    REQUIRE(blk.blockCount() == 1);
    const DataBlock &a = *blk.getBlock(0);
    REQUIRE(a.paramCount() == 2);
    check_comment_param(a, 1, CommentPlacement::EndOfLine, CommentStyle::Cpp, "end-of-line note");
    REQUIRE(a.blockCount() == 1);
    check_comment_block(a, 0, CommentPlacement::OwnLine, CommentStyle::Cpp, "tail");
  }

  ParseCommentsAsParamsGuard guard(false);
  CHECK(format_blk(blk) == "a{\r\n  x:i=1\r\n}\r\n");
}

TEST_CASE("DataBlock ignores comments when preservation is disabled", "[datablock][comments]")
{
  ParseCommentsAsParamsGuard guard(false);

  // BLK input:
  //   a{
  //     x:i=1 // end-of-line note x
  //     // own-line note after x
  //     /* own-line C-style note */
  //     y:i=2 /* end-of-line C-style note y */
  //     /* nested /* inner */ outer */
  //   }
  //   // own-line note before b
  //   b{
  //     z:i=3
  //   } // end-of-line note after b
  //   // end-of-file note
  const DataBlock blk = load_blk("a{\n  x:i=1 // end-of-line note x\n  // own-line note after x\n"
                                 "  /* own-line C-style note */\n  y:i=2 /* end-of-line C-style note y */\n"
                                 "  /* nested /* inner */ outer */\n}\n// own-line note before b\n"
                                 "b{\n  z:i=3\n} // end-of-line note after b\n// end-of-file note\n");
  REQUIRE(blk.paramCount() == 0);
  REQUIRE(blk.blockCount() == 2);

  const DataBlock &a = *blk.getBlock(0);
  CHECK(strcmp(a.getBlockName(), "a") == 0);
  REQUIRE(a.paramCount() == 2);
  CHECK(strcmp(a.getParamName(0), "x") == 0);
  CHECK(a.getInt(0) == 1);
  CHECK(strcmp(a.getParamName(1), "y") == 0);
  CHECK(a.getInt(1) == 2);
  CHECK(a.blockCount() == 0);

  const DataBlock &b = *blk.getBlock(1);
  CHECK(strcmp(b.getBlockName(), "b") == 0);
  REQUIRE(b.paramCount() == 1);
  CHECK(strcmp(b.getParamName(0), "z") == 0);
  CHECK(b.getInt(0) == 3);
  CHECK(b.blockCount() == 0);

  CHECK(format_blk(blk) == "a{\r\n  x:i=1\r\n  y:i=2\r\n}\r\n\r\nb{\r\n  z:i=3\r\n}\r\n");
}

TEST_CASE("DataBlock handles comments around multiline strings when preservation is disabled", "[datablock][comments]")
{
  ParseCommentsAsParamsGuard guard(false);

  // BLK input:
  //   s{
  //     a:t="""
  //   hello
  //   """ // end-of-line note after a
  //     // own-line note after a
  //     b:t="""
  //   world
  //   """
  //     // own-line note before params
  //     params{
  //       x:i=1
  //     }
  //   }
  const DataBlock blk = load_blk("s{\n  a:t=\"\"\"\nhello\n\"\"\" // end-of-line note after a\n"
                                 "  // own-line note after a\n  b:t=\"\"\"\nworld\n\"\"\"\n"
                                 "  // own-line note before params\n  params{\n    x:i=1\n  }\n}\n");
  REQUIRE(blk.blockCount() == 1);
  const DataBlock &s = *blk.getBlock(0);
  CHECK(strcmp(s.getBlockName(), "s") == 0);
  REQUIRE(s.paramCount() == 2);
  CHECK(strcmp(s.getParamName(0), "a") == 0);
  CHECK(strcmp(s.getStr(0), "hello") == 0);
  CHECK(strcmp(s.getParamName(1), "b") == 0);
  CHECK(strcmp(s.getStr(1), "world") == 0);
  REQUIRE(s.blockCount() == 1);
  const DataBlock &params = *s.getBlock(0);
  CHECK(strcmp(params.getBlockName(), "params") == 0);
  REQUIRE(params.paramCount() == 1);
  CHECK(params.getInt("x", 0) == 1);
  CHECK(params.blockCount() == 0);
  CHECK(format_blk(blk) == "s{\r\n  a:t=\"hello\"\r\n  b:t=\"world\"\r\n\r\n  params{\r\n    x:i=1\r\n  }\r\n}\r\n");
}

TEST_CASE("DataBlock keeps comment markers inside strings when preservation is disabled", "[datablock][comments]")
{
  ParseCommentsAsParamsGuard guard(false);

  // BLK input:
  //   g{
  //     a:t="// not a comment" // real comment
  //     b:t="/* not a comment either */" /* real C comment */
  //     c:t="value // with /* markers */"
  //   }
  const DataBlock blk = load_blk("g{\n  a:t=\"// not a comment\" // real comment\n"
                                 "  b:t=\"/* not a comment either */\" /* real C comment */\n"
                                 "  c:t=\"value // with /* markers */\"\n}\n");
  REQUIRE(blk.blockCount() == 1);
  const DataBlock &g = *blk.getBlock(0);
  REQUIRE(g.paramCount() == 3);
  CHECK(strcmp(g.getParamName(0), "a") == 0);
  CHECK(strcmp(g.getStr(0), "// not a comment") == 0);
  CHECK(strcmp(g.getParamName(1), "b") == 0);
  CHECK(strcmp(g.getStr(1), "/* not a comment either */") == 0);
  CHECK(strcmp(g.getParamName(2), "c") == 0);
  CHECK(strcmp(g.getStr(2), "value // with /* markers */") == 0);
  CHECK(g.blockCount() == 0);
  CHECK(format_blk(blk) == "g{\r\n  a:t=\"// not a comment\"\r\n"
                           "  b:t=\"/* not a comment either */\"\r\n  c:t=\"value // with /* markers */\"\r\n}\r\n");
}

TEST_CASE("DataBlock tracks line numbers across comments when preservation is disabled", "[datablock][comments]")
{
  ParseCommentsAsParamsGuard guard(false);
  FatalFlagsGuard fatalGuard;
  fatalGuard.setAllNonFatal();
  ErrorCollector collector;
  DataBlock::InstallReporterRAII reporter(&collector);

  // BLK input:
  //   g{
  //     // own-line note
  //     x:i=1 // end-of-line note
  //     /* multiline
  //     C-style note */
  //     bad:::
  //   }
  const char *lf = "g{\n  // own-line note\n  x:i=1 // end-of-line note\n  /* multiline\n  C-style note */\n  bad:::\n}\n";
  DataBlock lfBlk;
  CHECK(!lfBlk.loadText(lf, static_cast<int>(strlen(lf)), "comments.blk"));
  REQUIRE(!collector.empty());
  CHECK(strstr(collector.errors.back().text.str(), ",6:") != nullptr);

  // BLK input (CRLF):
  //   g{
  //     // own-line note
  //     x:i=1 // end-of-line note
  //     /* multiline
  //     C-style note */
  //     bad:::
  //   }
  const char *crlf =
    "g{\r\n  // own-line note\r\n  x:i=1 // end-of-line note\r\n  /* multiline\r\n  C-style note */\r\n  bad:::\r\n}\r\n";
  collector.clear();
  DataBlock crlfBlk;
  CHECK(!crlfBlk.loadText(crlf, static_cast<int>(strlen(crlf)), "comments.blk"));
  REQUIRE(!collector.empty());
  CHECK(strstr(collector.errors.back().text.str(), ",6:") != nullptr);
}

TEST_CASE("DataBlock compact output skips comments when preservation is disabled", "[datablock][comments]")
{
  ParseCommentsAsParamsGuard guard(false);

  // BLK input:
  //   a{
  //     x:i=1 // end-of-line note
  //     // own-line note
  //   } // after block
  //   b{
  //     y:i=2
  //   }
  const char *text = "a{\n  x:i=1 // end-of-line note\n  // own-line note\n} // after block\nb{\n  y:i=2\n}\n";
  const DataBlock blk = load_blk(text);
  REQUIRE(blk.blockCount() == 2);
  CHECK(format_blk_compact(blk) == "a{x:i=1;}\nb{y:i=2;}\n");
}

TEST_CASE("DataBlock parses comments identically when preservation is disabled", "[datablock][comments]")
{
  const char *withoutComments = "a{\n  x:i=1\n  y:i=2\n}\n";
  DataBlock ignored;
  {
    ParseCommentsAsParamsGuard guard(false);
    ignored = load_blk("a{\n  x:i=1 // end-of-line note\n  // own-line note\n  y:i=2\n}\n// end-of-file note\n");
  }
  const DataBlock plain = load_blk(withoutComments);
  CHECK(ignored == plain);
}

TEST_CASE("DataBlock keeps ignored comments absent when preservation is re-enabled", "[datablock][comments]")
{
  DataBlock blk;
  {
    ParseCommentsAsParamsGuard guard(false);
    // BLK input:
    //   a{
    //     x:i=1 // end-of-line note
    //     // own-line note
    //   }
    blk = load_blk("a{\n  x:i=1 // end-of-line note\n  // own-line note\n}\n");
  }

  ParseCommentsAsParamsGuard guard(true);
  CHECK(format_blk(blk) == "a{\r\n  x:i=1\r\n}\r\n");
}

TEST_CASE("DataBlock preserves comment-only file", "[datablock][comments]")
{
  ParseCommentsAsParamsGuard guard(true);

  // BLK input:
  //   // only comment
  const DataBlock blk = load_blk("// only comment\n");
  REQUIRE(blk.paramCount() == 0);
  REQUIRE(blk.blockCount() == 1);
  check_comment_block(blk, 0, CommentPlacement::OwnLine, CommentStyle::Cpp, "only comment");
  CHECK(format_blk(blk) == "// only comment\r\n");
}
