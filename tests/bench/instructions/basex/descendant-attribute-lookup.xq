let $scope := /site/people,
    $probes := $scope/person[1 to 1500]/@id ! string()
return for $probe in $probes
       return $scope/descendant::person[@id = $probe]/name/string()
