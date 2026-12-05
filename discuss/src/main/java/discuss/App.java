package discuss;

import io.javalin.Javalin;
import io.javalin.http.Context;
import io.javalin.rendering.template.JavalinThymeleaf;
import org.thymeleaf.TemplateEngine;
import org.thymeleaf.templatemode.TemplateMode;
import org.thymeleaf.templateresolver.ClassLoaderTemplateResolver;

import java.time.Instant;
import java.time.LocalDate;
import java.time.ZoneOffset;
import java.time.format.DateTimeFormatter;
import java.util.*;

public class App {

    static final String MOD_SECRET = System.getenv().getOrDefault("MOD_SECRET", "changeme");
    static final String OWNER_NAME = System.getenv().getOrDefault("OWNER_NAME", "julian");
    static final int PAGE_SIZE = 20;
    static final int RATE_LIMIT_SECONDS = 30;

    static Db db;

    public static void main(String[] args) {
        String dbPath = System.getenv().getOrDefault("DB_PATH", "discuss.db");
        db = new Db(dbPath);

        // thymeleaf setup
        ClassLoaderTemplateResolver resolver = new ClassLoaderTemplateResolver();
        resolver.setPrefix("/templates/");
        resolver.setSuffix(".html");
        resolver.setTemplateMode(TemplateMode.HTML);
        resolver.setCharacterEncoding("UTF-8");

        TemplateEngine engine = new TemplateEngine();
        engine.setTemplateResolver(resolver);

        Javalin app = Javalin.create(config -> {
            config.staticFiles.add("/static");
            config.fileRenderer(new JavalinThymeleaf(engine));
        }).start(7070);

        app.exception(Exception.class, (e, ctx) -> {
            e.printStackTrace();
            ctx.status(500).result("Server Error");
        });

        // mobile redirect for forum (not chat)
        app.before("/discuss/*", ctx -> redirectMobile(ctx, "/read" + ctx.path()));
        app.before("/discuss", ctx -> redirectMobile(ctx, "/read/discuss"));
        app.before("/submit", ctx -> redirectMobile(ctx, "/read/discuss"));
        app.before("/thread/*", ctx -> redirectMobile(ctx, "/read" + ctx.path()));

        // ---- PUBLIC ROUTES ----

        app.get("/", ctx -> ctx.redirect("/discuss"));

        app.get("/discuss", ctx -> {
            boolean stumble = ctx.queryParam("stumble") != null;
            int page = intParam(ctx, "page", 0);

            Long seed = stumble ? null : LocalDate.now().toEpochDay();
            List<Post> posts = db.getTopLevelPosts(page, PAGE_SIZE, seed);
            int total = db.getTopLevelCount();
            int totalPages = (int) Math.ceil((double) total / PAGE_SIZE);

            // get reply counts
            Map<Integer, Integer> replyCounts = new HashMap<>();
            for (Post p : posts) {
                replyCounts.put(p.id(), db.getReplyCount(p.id()));
            }

            Map<String, Object> model = baseModel(ctx);
            model.put("posts", posts);
            model.put("replyCounts", replyCounts);
            model.put("page", page);
            model.put("totalPages", totalPages);
            model.put("stumble", stumble);
            ctx.render("threads.html", model);
        });

        app.get("/thread/{id}", ctx -> {
            int id = Integer.parseInt(ctx.pathParam("id"));
            Post thread = db.getPost(id);
            if (thread == null || !thread.isTopLevel()) {
                ctx.status(404).result("not found");
                return;
            }

            List<Post> replies = db.getThreadReplies(id);
            int replyCount = (int) replies.stream()
                .filter(r -> "visible".equals(r.state())).count();

            Long colorSeed = ctx.queryParam("cseed") != null
                ? Long.parseLong(ctx.queryParam("cseed"))
                : System.currentTimeMillis();
            List<String> palette = ColorPalette.forPicker(colorSeed);

            Map<String, Object> model = baseModel(ctx);
            model.put("thread", thread);
            model.put("replies", replies);
            model.put("replyCount", replyCount);
            model.put("palette", palette);
            model.put("colorSeed", colorSeed);
            ctx.render("thread.html", model);
        });

        app.get("/submit", ctx -> {
            Long colorSeed = ctx.queryParam("cseed") != null
                ? Long.parseLong(ctx.queryParam("cseed"))
                : System.currentTimeMillis();
            List<String> palette = ColorPalette.forPicker(colorSeed);

            Map<String, Object> model = baseModel(ctx);
            model.put("palette", palette);
            model.put("colorSeed", colorSeed);
            ctx.render("submit.html", model);
        });

        app.post("/submit", ctx -> {
            if (!isOwner(ctx) && db.isRateLimited(ctx.ip(), RATE_LIMIT_SECONDS)) {
                ctx.status(429).result("slow down");
                return;
            }

            String title = ctx.formParam("title");
            String url = ctx.formParam("url");
            String body = ctx.formParam("body");
            String author = ctx.formParam("author");
            String color1 = ctx.formParam("color1");
            String color2 = ctx.formParam("color2");

            if (title == null || title.isBlank() || body == null || body.isBlank()) {
                ctx.status(400).result("title and body required");
                return;
            }

            boolean owner = isOwner(ctx);
            if (owner) author = OWNER_NAME;

            int id = db.createPost(title, url, body,
                author != null ? author : "anon",
                color1, color2, ctx.ip(), owner);

            if (owner) {
                ctx.redirect("/thread/" + id);
            } else {
                ctx.redirect("/discuss?submitted=1");
            }
        });

        app.post("/thread/{id}/reply", ctx -> {
            if (!isOwner(ctx) && db.isRateLimited(ctx.ip(), RATE_LIMIT_SECONDS)) {
                ctx.status(429).result("slow down");
                return;
            }

            int threadId = Integer.parseInt(ctx.pathParam("id"));
            String parentIdStr = ctx.formParam("parent_id");
            int parentId = parentIdStr != null ? Integer.parseInt(parentIdStr) : threadId;

            String body = ctx.formParam("body");
            String url = ctx.formParam("url");
            String author = ctx.formParam("author");
            String color1 = ctx.formParam("color1");
            String color2 = ctx.formParam("color2");

            if (body == null || body.isBlank()) {
                ctx.status(400).result("body required");
                return;
            }

            boolean owner = isOwner(ctx);
            if (owner) author = OWNER_NAME;

            db.createReply(parentId, body, url,
                author != null ? author : "anon",
                color1, color2, ctx.ip(), owner);

            ctx.redirect("/thread/" + threadId);
        });

        app.get("/about", ctx -> {
            Map<String, Object> model = baseModel(ctx);
            ctx.render("about.html", model);
        });

        // ---- MOBILE READ-ONLY ROUTES ----

        app.get("/read/discuss", ctx -> {
            boolean stumble = ctx.queryParam("stumble") != null;
            int page = intParam(ctx, "page", 0);
            Long seed = stumble ? null : LocalDate.now().toEpochDay();
            List<Post> posts = db.getTopLevelPosts(page, PAGE_SIZE, seed);
            int total = db.getTopLevelCount();
            int totalPages = (int) Math.ceil((double) total / PAGE_SIZE);
            Map<Integer, Integer> replyCounts = new HashMap<>();
            for (Post p : posts) replyCounts.put(p.id(), db.getReplyCount(p.id()));

            Map<String, Object> model = baseModel(ctx);
            model.put("posts", posts);
            model.put("replyCounts", replyCounts);
            model.put("page", page);
            model.put("totalPages", totalPages);
            model.put("stumble", stumble);
            model.put("mobile", true);
            ctx.render("threads.html", model);
        });

        app.get("/read/thread/{id}", ctx -> {
            int id = Integer.parseInt(ctx.pathParam("id"));
            Post thread = db.getPost(id);
            if (thread == null || !thread.isTopLevel()) {
                ctx.status(404).result("not found");
                return;
            }
            List<Post> replies = db.getThreadReplies(id);
            int replyCount = (int) replies.stream()
                .filter(r -> "visible".equals(r.state())).count();

            Map<String, Object> model = baseModel(ctx);
            model.put("thread", thread);
            model.put("replies", replies);
            model.put("replyCount", replyCount);
            model.put("mobile", true);
            ctx.render("thread.html", model);
        });

        // ---- MODERATION ROUTES ----

        app.before("/mod", ctx -> requireOwner(ctx));
        app.before("/mod/*", ctx -> requireOwner(ctx));

        app.get("/mod", ctx -> {
            List<Post> queue = db.getQueue();
            Map<String, Object> model = baseModel(ctx);
            model.put("queue", queue);
            ctx.render("mod.html", model);
        });

        app.post("/mod/{id}", ctx -> {
            int postId = Integer.parseInt(ctx.pathParam("id"));
            String action = ctx.formParam("action");
            String reason = ctx.formParam("reason");

            if ("remove".equals(action) && (reason == null || reason.isBlank())) {
                ctx.status(400).result("reason required for removal");
                return;
            }

            db.moderatePost(postId, action, reason);
            ctx.redirect("/mod");
        });

        // ---- RSS ----

        app.get("/rss", ctx -> {
            List<Post> posts = db.getTopLevelPosts(0, 20, null);
            StringBuilder xml = new StringBuilder();
            xml.append("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n");
            xml.append("<rss version=\"2.0\">\n<channel>\n");
            xml.append("<title>julianjocque.com/discuss</title>\n");
            xml.append("<link>http://localhost:7070/discuss</link>\n");
            xml.append("<description>ascii only. be interesting or be quiet.</description>\n");
            for (Post p : posts) {
                xml.append("<item>\n");
                xml.append("<title>").append(escapeXml(p.title())).append("</title>\n");
                xml.append("<link>http://localhost:7070/thread/").append(p.id()).append("</link>\n");
                xml.append("<description>").append(escapeXml(p.body())).append("</description>\n");
                xml.append("<pubDate>").append(formatRssDate(p.createdAt())).append("</pubDate>\n");
                xml.append("</item>\n");
            }
            xml.append("</channel>\n</rss>");
            ctx.contentType("application/rss+xml").result(xml.toString());
        });

        System.out.println();
        System.out.println("  discuss is running at http://localhost:7070/discuss");
        System.out.println("  mod queue at http://localhost:7070/mod");
        System.out.println("  MOD_SECRET: " + (MOD_SECRET.equals("changeme") ? "!! USING DEFAULT — set MOD_SECRET env var !!" : "set"));
        System.out.println();
    }

    // -------------------------------------------------------
    // HELPERS
    // -------------------------------------------------------

    static boolean isOwner(Context ctx) {
        String cookie = ctx.cookie("mod");
        return MOD_SECRET.equals(cookie);
    }

    static void requireOwner(Context ctx) {
        // also accept ?secret= param for initial cookie set
        String secretParam = ctx.queryParam("secret");
        if (secretParam != null && MOD_SECRET.equals(secretParam)) {
            ctx.cookie("mod", MOD_SECRET, 60 * 60 * 24 * 365);
            return;
        }
        if (!isOwner(ctx)) {
            ctx.status(403).result("no");
        }
    }

    static void redirectMobile(Context ctx, String target) {
        String ua = ctx.userAgent();
        if (ua != null && ua.matches(".*(Mobile|Android|iPhone).*")) {
            ctx.redirect(target);
        }
    }

    static Map<String, Object> baseModel(Context ctx) {
        Map<String, Object> m = new HashMap<>();
        m.put("isOwner", isOwner(ctx));
        m.put("ownerName", OWNER_NAME);
        m.put("mobile", false);
        m.put("now", System.currentTimeMillis());
        return m;
    }

    static int intParam(Context ctx, String name, int defaultVal) {
        String v = ctx.queryParam(name);
        if (v == null) return defaultVal;
        try { return Integer.parseInt(v); }
        catch (NumberFormatException e) { return defaultVal; }
    }

    static String escapeXml(String s) {
        if (s == null) return "";
        return s.replace("&", "&amp;").replace("<", "&lt;")
                .replace(">", "&gt;").replace("\"", "&quot;");
    }

    static String formatRssDate(long epoch) {
        return DateTimeFormatter.RFC_1123_DATE_TIME.format(
            Instant.ofEpochSecond(epoch).atOffset(ZoneOffset.UTC));
    }
}
