/site/closed_auctions !
  count(take-while(child::closed_auction, function($row) { $row/buyer/@person = 'p1' }))
