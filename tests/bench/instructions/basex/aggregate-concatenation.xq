let $readings := (1 to 300000, reverse(1 to 300000), -2, 7)
return (sum($readings), min($readings), max($readings), avg($readings) gt 150000)
