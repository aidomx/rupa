#pragma once

#include "interpreter/value.h"

#include "interpreter/interpreter.h"
#include "ir/debug.h"
#include "ir/execute.h"
#include "ir/ir.h"
#include "ir/rewrite.h"
#include "codegen/c.h"
#include "codegen/wasm.h"
#include "codegen/backend.h"
#include "lexer/lexer.h"
#include "parser/parser.h"
#include "semantic/analyzer.h"
#include "semantic/eventloop.h"
#include "semantic/symbol.h"
#include "semantic/value.h"
