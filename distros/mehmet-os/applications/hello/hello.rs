// The same hello as hello.c, written in Rust.
use std::os::unix::process::parent_id;
use std::process;

fn main() {
    println!("Hello World from Mehmet Linux!");
    println!("This is Rust.");
    println!("I am process {}, started by process {}.",
             process::id(), parent_id());
}
