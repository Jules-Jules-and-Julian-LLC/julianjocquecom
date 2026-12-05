package discuss;

import java.time.Instant;
import java.time.ZoneOffset;
import java.time.format.DateTimeFormatter;

public record Post(
    int id,
    Integer parentId,
    String path,
    String url,
    String title,
    String body,
    String author,
    String color1,
    String color2,
    String ip,
    long createdAt,
    String state,
    String modReason,
    int pinned,
    Integer pinOrder,
    int weight
) {
    private static final DateTimeFormatter DATE_FMT = DateTimeFormatter.ofPattern("yyyy-MM-dd");
    private static final DateTimeFormatter DATETIME_FMT = DateTimeFormatter.ofPattern("yyyy-MM-dd HH:mm");

    public int depth() {
        return (int) path.chars().filter(c -> c == '.').count();
    }

    public boolean isTopLevel() {
        return parentId == null;
    }

    public String date() {
        return Instant.ofEpochSecond(createdAt).atOffset(ZoneOffset.UTC).format(DATE_FMT);
    }

    public String datetime() {
        return Instant.ofEpochSecond(createdAt).atOffset(ZoneOffset.UTC).format(DATETIME_FMT);
    }
}
