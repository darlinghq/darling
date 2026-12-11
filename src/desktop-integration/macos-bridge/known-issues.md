# GUI bridge known issues

- A guest that publishes a huge `seq_ready` locks out all later frames (sequence must not go backwards);
  the bridge keeps the last good frame and reports rejections (first 8, then every 100th). Decide later
  whether it should drop the guest instead.
- Frames can tear when the guest writes pixels during the bridge's copy (see PROVENANCE.md).
