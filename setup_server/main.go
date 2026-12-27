package main

import (
	"encoding/json"
	"fmt"
	"io/ioutil"
	"net/http"
	"os"
	"path/filepath"
)

type Client struct {
	ID       string `json:"id"`
	Name     string `json:"name"`
	Connected bool   `json:"connected"`
}

type SetupServer struct {
	Clients map[string]*Client
	Port    int
}

func NewSetupServer(port int) *SetupServer {
	return &SetupServer{
		Clients: make(map[string]*Client),
		Port:    port,
	}
}

func (s *SetupServer) RegisterClient(name string) string {
	id := fmt.Sprintf("client_%d", len(s.Clients)+1)
	s.Clients[id] = &Client{ID: id, Name: name, Connected: true}
	return id
}

func main() {
	srv := NewSetupServer(47802)

	http.HandleFunc("/api/register", func(w http.ResponseWriter, r *http.Request) {
		var req struct{ Name string }
		body, _ := ioutil.ReadAll(r.Body)
		json.Unmarshal(body, &req)
		id := srv.RegisterClient(req.Name)
		json.NewEncoder(w).Encode(map[string]string{"id": id})
	})

	http.HandleFunc("/api/status", func(w http.ResponseWriter, r *http.Request) {
		json.NewEncoder(w).Encode(srv.Clients)
	})

	http.HandleFunc("/model/upload", func(w http.ResponseWriter, r *http.Request) {
		if r.Method == "POST" {
			file, _ := r.FormFile("model")
			defer file.Close()
			outPath := filepath.Join("/media/internal/.voxa", file.MultipartForm.File[0].Filename)
			os.MkdirAll("/media/internal/.voxa", 0755)
			out, _ := os.Create(outPath)
			defer out.Close()
			ioutil.Copy(out, file)
			w.WriteHeader(http.StatusOK)
			fmt.Fprintf(w, "Model uploaded to %s", outPath)
		}
	})

	fmt.Printf("Setup server on port %d\n", srv.Port)
	http.ListenAndServe(fmt.Sprintf(":%d", srv.Port), nil)
}