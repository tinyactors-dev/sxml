let $p := /word-loop
return concat("enum { JOB_DEFAULT=", $p/@default, ", JOB_MIN=", $p/number/@min, ", JOB_MAX=", $p/number/@max,
         ", DIGITS=", $p/number/decimal/@max-digits, ", PREFIX=", $p/case[read-suffix]/prefix/literal/@size,
         ", LAST_WINS=", if ($p/@jobs-update = "last") then 1 else 0, " };")
