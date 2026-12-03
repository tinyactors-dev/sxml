"""The fixed value facets and derivation tree of the XSD integer types."""
# Subtype tags are private. A contiguous range covers each derivation subtree.
# (tag, last descendant, minimum inclusive, maximum inclusive)
TYPES = {
    'nonPositiveInteger': (1,2,None,0),
    'negativeInteger': (2,2,None,-1),
    'long': (3,6,-(1<<63),(1<<63)-1),
    'int': (4,6,-(1<<31),(1<<31)-1),
    'short': (5,6,-32768,32767),
    'byte': (6,6,-128,127),
    'nonNegativeInteger': (7,12,0,None),
    'unsignedLong': (8,11,0,(1<<64)-1),
    'unsignedInt': (9,11,0,(1<<32)-1),
    'unsignedShort': (10,11,0,65535),
    'unsignedByte': (11,11,0,255),
    'positiveInteger': (12,12,1,None),
}
