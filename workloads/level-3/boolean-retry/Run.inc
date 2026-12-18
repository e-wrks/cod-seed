proc run(action rule:[-> bool] in G,inventory:UInt64,approved:UInt64,duty:UInt64) -> void ∀[const owner G] {
    effect @stock <- inventory;
    effect @approval <- approved;
    effect @on_duty <- duty;
    behave @print(if (rule()) { 1:UInt64 } else { 0:UInt64 });
}
