use std::os::unix::process::parent_id;
use std::{process, thread, time::Duration};

fn main() {
    println!("Hello from Rust! I am process {}, started by process {}.",
             process::id(), parent_id());
    for i in (1..=3).rev() {
        println!("{i} ...");
        thread::sleep(Duration::from_secs(1));
    }
    println!("Goodbye!");
}
