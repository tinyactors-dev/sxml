tree-sitter:parse("const x = 1;", "javascript")
  //variable_declarator/identifier[@field = "name"]
  ! string()
