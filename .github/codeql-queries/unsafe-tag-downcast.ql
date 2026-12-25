/**
 * @name Static cast to derived type without dynamic_cast
 * @description Using static_cast to convert CIccTag* to derived types without
 *              checking GetType() first can cause type confusion when malformed
 *              profiles report incorrect tag type signatures. Prefer
 *              dynamic_cast or verify GetType() matches before static_cast.
 * @kind problem
 * @problem.severity warning
 * @precision medium
 * @id iccdev/unsafe-tag-downcast
 * @tags security
 *       correctness
 *       external/cwe/cwe-843
 */

import cpp

// FindTagOfType checks the tag's runtime signature before returning it.
// The requested signature must also match the destination class.
predicate isMatchingTypedLookup(StaticCast cast) {
  exists(FunctionCall lookup, MemberFunction finder, MemberFunction getter,
    EnumConstantAccess requested, EnumConstantAccess returned, ReturnStmt ret |
    lookup = cast.getExpr().getUnconverted() and
    finder = lookup.getTarget() and
    finder.getDeclaringType().getName() = "CIccProfile" and
    finder.getName() = "FindTagOfType" and
    requested = lookup.getArgument(1).getUnconverted() and
    getter.getDeclaringType() = cast.getType().stripType() and
    getter.getName() = "GetType" and
    getter.getNumberOfParameters() = 0 and
    getter.getBlock().getNumStmt() = 1 and
    ret = getter.getBlock().getStmt(0) and
    returned = ret.getExpr().getUnconverted() and
    requested.getTarget() = returned.getTarget()
  )
}

from StaticCast cast
where
  // Casting from CIccTag* (or CIccTag&)
  cast.getExpr().getType().stripType().getName().matches("CIccTag") and
  // To a derived type
  cast.getType().stripType().getName().matches("CIcc%") and
  cast.getType().stripType().getName() != "CIccTag" and
  not isMatchingTypedLookup(cast) and
  // Not preceded by a GetType() check within 8 lines
  not exists(FunctionCall typeCheck |
    typeCheck.getTarget().getName() = "GetType" and
    typeCheck.getLocation().getFile() = cast.getLocation().getFile() and
    typeCheck.getLocation().getStartLine() >= cast.getLocation().getStartLine() - 8 and
    typeCheck.getLocation().getStartLine() <= cast.getLocation().getStartLine()
  ) and
  // In tool files (library has its own type dispatch)
  cast.getFile().getRelativePath().matches("%Tools/%")
select cast,
  "static_cast from CIccTag* to " + cast.getType().stripType().getName() +
  " without GetType() check. Malformed profiles may have mismatched type signatures (CWE-843)."
