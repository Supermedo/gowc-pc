// SuperMedo God of War Collection PC - decompiled GOW1: TinyXPath (0x307548..0x3184f8).
//
// Bluepoint's copy of TinyXPath on top of TinyXML. Expression values, the processor's action list, the
// node-set, and the xpath_stream / lexer sit in this range. TinyXML itself is in src/gow1/xml (read-only
// for the XPath code); ActionStore and TiXml* APIs are declared from tinyxml.h.
#pragma once
#include "gow1/xml/tinyxml.h"
#include "gowc/types.h"

namespace gowc::xpath {

using gowc::xml::ActionStore;
using gowc::xml::StdString;
using gowc::xml::TiXmlAttribute;
using gowc::xml::TiXmlElement;
using gowc::xml::TiXmlNode;

// expression content_type (expression +0x3c)
enum ContentType : s32 {
    kContentBool = 0,
    kContentString = 1,
    kContentInt = 2,
    kContentDouble = 3,
    kContentNodeSet = 4,
    kContentEmpty = 5,   // default in the processor's embedded result
};

// node_set: parallel arrays of node-or-attribute pointers and a per-slot "is attribute" byte
struct NodeSet {
    be<u32> count;                         // 0x00
    bep<bep<void>> nodes;                  // 0x04  TiXmlNode* or TiXmlAttribute*
    bep<u8> is_attrib;                     // 0x08  0 = node, nonzero = attribute
};
GOWC_SIZE(NodeSet, 0x0c);

// one value on the expression stack (0x48 bytes; heap copies are linked through `next`)
struct Expression {
    StdString string_value;                // 0x00  (kContentString)
    u8 bool_value;                         // 0x1c  (kContentBool)
    u8 _pad_1d[3];
    be<s32> int_value;                     // 0x20  (kContentInt)
    be<f64> double_value;                  // 0x28  (kContentDouble)
    NodeSet node_set;                      // 0x30  (kContentNodeSet)
    be<s32> content_type;                  // 0x3c
    bep<Expression> next;                  // 0x40  stack link
    u8 _pad_44[4];
};
GOWC_SIZE(Expression, 0x48);

struct ExpressionStack {
    bep<Expression> top;                   // 0x00
    be<s32> count;                         // 0x04
};
GOWC_SIZE(ExpressionStack, 0x08);

// xpath_stream base (built by stream_construct 0x3114f0); fields used by the processor follow at +0x20
struct XPathStream {
    bep<const void> vt;                    // 0x00
    be<u32> xpath_len;                     // 0x04  strlen(xpath)+1
    bep<char> xpath_buf;                   // 0x08
    bep<char> xpath_cur;                   // 0x0c
    bep<char> xpath_end;                   // 0x10
    u8 xpath_ok;                           // 0x14
    u8 _pad_15[3];
    bep<void> token_tree;                  // 0x18
    u8 _pad_1c[4];
};
GOWC_SIZE(XPathStream, 0x20);

// xpath_processor : xpath_stream
struct XPathProcessor {
    XPathStream stream;                    // 0x00
    ExpressionStack stack;                 // 0x20
    ActionStore actions;                   // 0x28
    bep<TiXmlNode> absolute_root;          // 0x38  synthetic <root> wrapper (see processor_tree_prepare)
    bep<TiXmlNode> context_node;           // 0x3c
    Expression result;                     // 0x40..0x87 (type at +0x7c, node_set at +0x70)
    // +0x80 is result.next; the constructor stores the context "is attribute" flag in its low byte
    // +0x84..+0x8c temporarily hold the real root's parent/prev/next while the wrapper is linked
    u8 _pad_88[8];
    bep<TiXmlNode> root_node;              // 0x90  caller-supplied document / start node
};
GOWC_OFFSET(XPathProcessor, stack, 0x20);
GOWC_OFFSET(XPathProcessor, actions, 0x28);
GOWC_OFFSET(XPathProcessor, absolute_root, 0x38);
GOWC_OFFSET(XPathProcessor, context_node, 0x3c);
GOWC_OFFSET(XPathProcessor, result, 0x40);
GOWC_OFFSET(XPathProcessor, root_node, 0x90);

inline u8& processor_context_is_attrib(XPathProcessor* self) {
    return *reinterpret_cast<u8*>(&self->result.next);
}

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
GOWC_OFFSET(Expression, bool_value, 0x1c);
GOWC_OFFSET(Expression, int_value, 0x20);
GOWC_OFFSET(Expression, double_value, 0x28);
GOWC_OFFSET(Expression, node_set, 0x30);
GOWC_OFFSET(Expression, content_type, 0x3c);
GOWC_OFFSET(Expression, next, 0x40);
GOWC_OFFSET(NodeSet, nodes, 0x04);
GOWC_OFFSET(NodeSet, is_attrib, 0x08);
#pragma clang diagnostic pop

// ---- expression stack (unit 133)
void expression_stack_construct(ExpressionStack* self);                         // 0x30f390 / 0x30f3a0
Expression* expression_stack_at(ExpressionStack* self, u32 index);              // 0x30f3b0
Expression* expression_stack_top(ExpressionStack* self);                        // 0x30f4a4
s32 expression_stack_top_as_int(ExpressionStack* self);                         // 0x30f508
void expression_stack_pop(ExpressionStack* self);                               // 0x30f584
void expression_stack_pop_n(ExpressionStack* self, s32 n);                      // 0x30f6b8
void expression_stack_clear(ExpressionStack* self);                             // 0x30f718 / 0x30f76c
NodeSet* expression_stack_pop_node_set(NodeSet* out, ExpressionStack* self);    // 0x30f7c4
u8 expression_stack_pop_bool(ExpressionStack* self);                            // 0x30f894
s32 expression_stack_pop_int(ExpressionStack* self);                            // 0x30f938
void expression_stack_push(ExpressionStack* self, Expression* src);             // 0x30fc84
void expression_stack_push_double(ExpressionStack* self, f64 value);            // 0x31068c
void expression_stack_push_int(ExpressionStack* self, s32 value, const char* name); // 0x310824
void expression_stack_push_bool(ExpressionStack* self, u8 value);               // 0x311284
void expression_stack_push_string(ExpressionStack* self, const StdString* value); // 0x3109c4

// ---- node_set (unit 137)
void node_set_dump(NodeSet* self);                                              // 0x316088
void node_set_sort_by_document_order(NodeSet* self);                            // 0x3161d8
void node_set_add(NodeSet* self, void* node_or_attrib, u8 is_attrib);            // 0x316314
NodeSet* node_set_copy(NodeSet* dst, const NodeSet* src);                       // 0x316494 / 0x316a20 / 0x316ad0
void node_set_add_children(NodeSet* self, TiXmlNode* parent, const char* name); // 0x31655c
void node_set_add_descendants(NodeSet* self, TiXmlNode* parent, const char* name); // 0x3166d8
s32 node_set_compare(const void* a, const void* b);                             // 0x3166a0
void node_set_add_recursive(NodeSet* self, TiXmlNode* node, const char* name);  // 0x316880
void node_set_add_recursive_all(NodeSet* self, TiXmlNode* node);                // 0x316a18
void node_set_add_if_name_or_star(NodeSet* self, TiXmlNode* node, StdString* name); // 0x3172cc
StdString* node_set_to_string(StdString* out, const NodeSet* self);                 // 0x316b80
void node_set_add_following(NodeSet* self, TiXmlNode* node, const StdString* name); // 0x317584
void node_set_add_child_elements(NodeSet* self, TiXmlNode* node);                   // 0x31784c

// ---- xpath_processor small ops (unit 132)
void processor_op_mul_div_mod(XPathProcessor* self, Expression** args, s32 op);  // 0x307548
void processor_op_subtract(XPathProcessor* self, Expression** args);            // 0x3076ec
void processor_op_add(XPathProcessor* self, Expression** args);                 // 0x3077e0
void processor_fn_count(XPathProcessor* self, Expression** unused, Expression** args); // 0x3078d4
void processor_op_relational(XPathProcessor* self, Expression** args, u32 op);  // 0x307920
void processor_fn_true(XPathProcessor* self);                                   // 0x307afc
void processor_fn_false(XPathProcessor* self);                                  // 0x307b2c
void processor_op_and(XPathProcessor* self, Expression** args);                 // 0x307b5c
void processor_op_or(XPathProcessor* self, Expression** args);                  // 0x307c08
void processor_op_not(XPathProcessor* self, Expression** unused, Expression** args); // 0x307cb4
void processor_fn_position(XPathProcessor* self);                               // 0x307d00
void processor_fn_last(XPathProcessor* self);                                   // 0x307d50
void processor_fn_floor(XPathProcessor* self, Expression** unused, Expression** args); // 0x307d9c
void processor_fn_ceiling(XPathProcessor* self, Expression** unused, Expression** args); // 0x307e8c
void processor_pop_action(XPathProcessor* self, s32* action, s32* a1, s32* a2, StdString* lit); // 0x307f7c
void processor_v_action(XPathProcessor* self, s32 action, s32 a1, s32 a2, const char* literal); // 0x308010
void processor_tree_restore(XPathProcessor* self);                                // 0x3073e8
void* processor_result_attrib_at(XPathProcessor* self, u32 index);              // 0x308048
void* processor_result_node_at(XPathProcessor* self, u32 index);                // 0x3080a0

s32 context_last(TiXmlNode* node);                                              // 0x317ed8
s32 context_position(TiXmlNode* node, u8 is_attrib);                            // 0x317f30
s32 lex_test_id(const char* text, u32 len, s32 next_lex);                       // 0x314db4
StdString* string_from_double(StdString* out, f64 value);                       // 0x3156e0
StdString* string_from_int(StdString* out, s32 value);                          // 0x315b44
u8 node_set_contains(const NodeSet* self, void* node);                          // 0x315f60
void processor_equal_nodeset(XPathProcessor* self, Expression* ns_expr, Expression* other); // 0x30a0b8
void processor_construct(XPathProcessor* self, TiXmlNode* root, const char* xpath); // 0x308738 / 0x309cd4
void stream_construct(XPathStream* self, const char* xpath);                    // 0x3114f0 / 0x311654

// TinyXPath xpath_construct rule ids (lex_util.h) - action_store.action values
enum XPathConstruct : s32 {
    kXcUnknown = 0,
    kXcLocationPath = 1,
    kXcAbsoluteLocationPath = 2,
    kXcRelativeLocationPath = 3,
    kXcStep = 4,
    kXcAxisSpecifier = 5,
    kXcAxisName = 6,
    kXcNodeTest = 7,
    kXcPredicate = 8,
    kXcPredicateExpr = 9,
    kXcExpr = 14,
    kXcPrimaryExpr = 15,
    kXcFunctionCall = 16,
    kXcArgument = 17,
    kXcUnionExpr = 18,
    kXcPathExpr = 19,
    kXcFilterExpr = 20,
    kXcOrExpr = 21,
    kXcAndExpr = 22,
    kXcEqualityExpr = 23,
    kXcRelationalExpr = 24,
    kXcAdditiveExpr = 25,
    kXcMultiplicativeExpr = 26,
    kXcUnaryExpr = 27,
    kXcNameTest = 37,
    kXcXmlQName = 206,     // 0xce
    kXcXmlPrefix = 207,    // 0xcf
    kXcXmlLocalPart = 208, // 0xd0
};

void processor_op_equal(XPathProcessor* self, Expression** args);                   // 0x30a5f0
void processor_op_not_equal(XPathProcessor* self, Expression** args);               // 0x30a878
void processor_op_unary_minus(XPathProcessor* self);                                // 0x309df4
u8 processor_eval_predicate(XPathProcessor* self, TiXmlNode* node, u8 is_attrib);   // 0x30d3e0
void processor_execute_one(XPathProcessor* self, s32 expected_rule, bool skip_only); // 0x30b5b0
void processor_execute_absolute(XPathProcessor* self, s32 end_pos, s32 do_it, u8 abbrev); // 0x30e19c
void processor_execute_step(XPathProcessor* self, s32* relative_action, u8 skip_only);    // 0x30d51c
void processor_execute_function(XPathProcessor* self, StdString* name, u32 nargs,
                                Expression** args);                                      // 0x30aa00
Expression* processor_evaluate(Expression* out, XPathProcessor* self);                   // 0x30e3a0
f64 processor_compute_double(XPathProcessor* self);                                      // 0x30ed74
s32 processor_compute_int(XPathProcessor* self);                                         // 0x30eecc
StdString* processor_compute_string(StdString* out, XPathProcessor* self);                // 0x30f018
NodeSet* processor_compute_node_set(NodeSet* out, XPathProcessor* self);                 // 0x30f168
u32 processor_compute_node_set_size(XPathProcessor* self);                               // 0x30f324
void processor_stamp_subtree(XPathProcessor* self, TiXmlNode* node, s32* counter);       // 0x3080fc
void processor_stamp_document_order(XPathProcessor* self);                               // 0x308380
void processor_tree_prepare(XPathProcessor* self);                                       // 0x3083fc

xml::StdString* expression_stack_pop_string(xml::StdString* out, ExpressionStack* self); // 0x30f9dc
void expression_stack_push_node_set(ExpressionStack* self, const NodeSet* src);          // 0x310278

// token_syntax_decoder (token list + current + recursion); layout in stream_grammar.cpp
struct TokenSyntaxDecoder;
bool token_recognize(TokenSyntaxDecoder* decoder, s32 rule, bool o_final);  // 0x311880
void stream_syntax_decode(void* decoder);                                  // 0x313eec
void stream_tokenize_expression(void* decoder);                            // 0x317a50
bool lex_is_axis_name(s32 lex);                                            // 0x314cd0
s32 lex_class_from_byte(u32 ch);                                           // 0x314cc0
const char* lex_string_from_id(u32 lex);                                   // 0x3149d8

// Expression value converters just past the TinyXPath range (defined in src/sdk/ps3std/xpath_expr_convert.cpp).
xml::StdString* expression_to_string(xml::StdString* out, Expression* e);   // 0x3184f8
f64 expression_to_double(Expression* e);                                     // 0x3190e4
s32 expression_to_int(Expression* e);                                        // 0x319218
u8 expression_to_bool(Expression* e);                                        // 0x319338

}  // namespace gowc::xpath

// TinyXPath helpers the linker put in the C++-library range (defined in src/sdk/ps3std/).
namespace gowc::ps3std {
void node_set_add_if_named(xpath::NodeSet* ns, xml::TiXmlNode* node, xml::StdString* name);   // 0x443bf8
void expression_copy(xpath::Expression* dst, xpath::Expression* src);                        // 0x443d40
void expression_destruct(xpath::Expression* e);                                              // 0x4446c0
f64 ceil_d(f64 x);                                                                           // 0x319584
f64 floor_d(f64 x);                                                                          // 0x31967c
void qsort_wrap(void* base, u32 n, u32 width, int (*cmp)(const void*, const void*));         // 0x31e874
}  // namespace gowc::ps3std
