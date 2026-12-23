/**
 * @name JSON size cast to a narrower integer
 * @description A direct cast of a JSON size to a narrower integer can
 *              truncate the count. Verify that it fits the destination type.
 * @kind problem
 * @problem.severity error
 * @precision medium
 * @id iccdev/json-size-overflow
 * @tags security
 *       external/cwe/cwe-680
 *       external/cwe/cwe-190
 */

import cpp

from CStyleCast cast, FunctionCall sizeCall, IntegralType dest
where
  cast.getExpr() = sizeCall and
  (
    sizeCall.getFile().getRelativePath().matches("%IccJSON%") or
    sizeCall.getFile().getRelativePath().matches("%IccConnect%")
  ) and
  // Both IccJson aliases resolve to basic_json, including its inline ABI namespace.
  sizeCall.getTarget().hasQualifiedName("nlohmann", "basic_json", "size") and
  dest = cast.getType().getUnspecifiedType() and
  not dest instanceof BoolType and
  dest.getSize() < sizeCall.getType().getSize()
select cast,
  "JSON size is narrowed to " + cast.getType().getName() +
    ". Check that the count fits before converting it."
