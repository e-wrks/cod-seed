region Desk {
    ref item:StockCheck,
    ref customer:Preapproval,
    ref supervisor:Supervisor,
}

proc compare() -> void {
    own region desk:Desk <- make region {
        item = make StockCheck { article <- 1:UInt64 }
        customer = make Preapproval { account <- 2:UInt64 }
        supervisor = make Supervisor { team <- 3:UInt64 }
    }
    action saved = eligibility(desk.item, desk.customer, desk.supervisor);
    desk.supervisor = make Supervisor in desk { team <- 9:UInt64 };
    action fresh = eligibility(desk.item, desk.customer, desk.supervisor);
    effect @stock <- 1:UInt64;
    effect @approval <- 0:UInt64;
    effect @on_duty <- 0:UInt64;
    behave @print(if (saved()) { 1:UInt64 } else { 0:UInt64 });
    {{
        effect @on_duty <- 1:UInt64;
        behave @print(if (saved()) { 1:UInt64 } else { 0:UInt64 });
        behave @print(if (fresh()) { 1:UInt64 } else { 0:UInt64 });
    }};
    behave @print(if (saved()) { 1:UInt64 } else { 0:UInt64 });
}
compare();
