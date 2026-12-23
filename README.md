# c-small-http-server
A minimal HTTP server that dumps the request as response body.

## Run locally
```shell
$ make
$ ./server &
$ curl http://localhost:8080
```

## Run as a Heroku app
```shell
$ heroku create <app-name>
$ heroku buildpacks:add http://github.com/heroku/heroku-buildpack-c.git
$ git push heroku main
$ heroku open
```
