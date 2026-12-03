
define i32 @twice_plus_one(i32 %arg.x) {
entry:
  %param.x = alloca i32
  store i32 %arg.x, ptr %param.x
  %n22 = load i32, ptr %param.x
  %n24 = mul i32 %n22, 2
  %n29 = add i32 %n24, 1
  ret i32 %n29
}

