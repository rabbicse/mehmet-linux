// The same hello as hello.c, written in Go.
package main

import (
	"fmt"
	"os"
)

func main() {
	fmt.Println("Hello World from Mehmet Linux!")
	fmt.Println("This is Go.")
	fmt.Printf("I am process %d, started by process %d.\n",
		os.Getpid(), os.Getppid())
}
