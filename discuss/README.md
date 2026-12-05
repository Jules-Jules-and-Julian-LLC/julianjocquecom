# discuss

Spartan discussion forum for julianjocque.com.

SQLite + Java + HTML + CSS. No JavaScript on the forum.
Withered technology.

## requirements

- Java 21+
- Maven 3.8+

## run locally

```bash
# first run creates discuss.db with schema + seed data
mvn compile exec:java -Dexec.mainClass="discuss.App"
```

Open http://localhost:7070/discuss

## set your mod cookie

Visit this URL once to set the auth cookie (default secret):

```
http://localhost:7070/mod?secret=changeme
```

For production, set the `MOD_SECRET` environment variable:

```bash
MOD_SECRET=your-long-random-secret mvn compile exec:java -Dexec.mainClass="discuss.App"
```

Then visit `http://localhost:7070/mod?secret=your-long-random-secret` once.

## build fat jar

```bash
mvn package
java -jar target/discuss-0.1.0.jar
```

## deploy

Copy two files to your server:

```bash
scp target/discuss-0.1.0.jar server:
scp discuss.db server:   # or let it create fresh
```

On the server:

```bash
MOD_SECRET=your-secret java -jar discuss-0.1.0.jar
```

Put nginx in front for SSL. The full production setup:

```nginx
server {
    listen 443 ssl;
    server_name julianjocque.com;

    ssl_certificate /etc/letsencrypt/live/julianjocque.com/fullchain.pem;
    ssl_certificate_key /etc/letsencrypt/live/julianjocque.com/privkey.pem;

    location /discuss {
        proxy_pass http://127.0.0.1:7070;
        proxy_set_header X-Real-IP $remote_addr;
        proxy_set_header Host $host;
    }

    location /thread/ {
        proxy_pass http://127.0.0.1:7070;
        proxy_set_header X-Real-IP $remote_addr;
        proxy_set_header Host $host;
    }

    location /submit {
        proxy_pass http://127.0.0.1:7070;
        proxy_set_header X-Real-IP $remote_addr;
        proxy_set_header Host $host;
    }

    location /mod {
        proxy_pass http://127.0.0.1:7070;
        proxy_set_header X-Real-IP $remote_addr;
        proxy_set_header Host $host;
    }

    location /about {
        proxy_pass http://127.0.0.1:7070;
        proxy_set_header X-Real-IP $remote_addr;
        proxy_set_header Host $host;
    }

    location /read/ {
        proxy_pass http://127.0.0.1:7070;
        proxy_set_header X-Real-IP $remote_addr;
        proxy_set_header Host $host;
    }

    location /rss {
        proxy_pass http://127.0.0.1:7070;
        proxy_set_header Host $host;
    }

    location /style.css {
        proxy_pass http://127.0.0.1:7070;
        proxy_set_header Host $host;
        expires 1d;
    }
}
```

## environment variables

| variable | default | description |
|----------|---------|-------------|
| `MOD_SECRET` | `changeme` | cookie value for owner auth |
| `OWNER_NAME` | `julian` | displayed name for owner posts |
| `DB_PATH` | `discuss.db` | path to SQLite database file |

## backup

```bash
sqlite3 discuss.db ".backup backup-$(date +%Y%m%d).db"
```

## structure

```
Two files in production:
  discuss-0.1.0.jar    # the application
  discuss.db           # the database

That's it.
```
