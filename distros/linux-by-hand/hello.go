package main

import (
	"fmt"
	"os"
	"time"
)

func main() {
	fmt.Printf("Hello from Go! I am process %d, started by process %d.\n",
		os.Getpid(), os.Getppid())
	for i := 3; i > 0; i-- {
		fmt.Println(i, "...")
		time.Sleep(time.Second)
	}
	fmt.Println("Goodbye!")
}
