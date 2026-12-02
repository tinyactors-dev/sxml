let $document := .
return count(for $vertex in /graph/vertex[1 to 1500]
             return id(string($vertex/@next), $document))
