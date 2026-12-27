package dev.recomp.lar;
import in.dragonbra.javasteam.base.ClientMsgProtobuf; import in.dragonbra.javasteam.base.IPacketMsg; import in.dragonbra.javasteam.enums.EMsg; import in.dragonbra.javasteam.protobufs.steamclient.SteammessagesClientserverFriends.*; import in.dragonbra.javasteam.protobufs.steamclient.SteammessagesClientserverLogin.CMsgClientAccountInfo; import in.dragonbra.javasteam.steam.handlers.ClientMsgHandler;
/** The display name and picture of the signed-in account, and of nobody else. The library's own friends part is not used: this one reads a single entry and can never end the connection. */
final class Profile extends ClientMsgHandler {
  volatile String name = "", avatar = ""; volatile Runnable changed; volatile long me;
  static final int NAME = 2, PICTURE = 16;
  void ask(long id) { me = id; ClientMsgProtobuf<CMsgClientRequestFriendData.Builder> m = new ClientMsgProtobuf<>(CMsgClientRequestFriendData.class, EMsg.ClientRequestFriendData); m.getBody().setPersonaStateRequested(NAME | PICTURE).addFriends(id); getClient().send(m); }
  @Override public void handleMsg(IPacketMsg p) { try {
      if (p.getMsgType() == EMsg.ClientAccountInfo) { ClientMsgProtobuf<CMsgClientAccountInfo.Builder> m = new ClientMsgProtobuf<>(CMsgClientAccountInfo.class, p); take(m.getBody().getPersonaName(), null); }
      else if (p.getMsgType() == EMsg.ClientPersonaState) { ClientMsgProtobuf<CMsgClientPersonaState.Builder> m = new ClientMsgProtobuf<>(CMsgClientPersonaState.class, p); for (CMsgClientPersonaState.Friend f : m.getBody().getFriendsList()) if (me != 0 && f.getFriendid() == me) take(f.hasPlayerName() ? f.getPlayerName() : null, f.hasAvatarHash() ? hex(f.getAvatarHash().toByteArray()) : null); }
    } catch (Throwable e) { Steam.log.accept("the profile could not be read", e); } }
  void take(String n, String a) { boolean x = false; if (n != null && !n.isEmpty() && !n.equals(name)) { name = n; x = true; } if (a != null && !a.equals(avatar)) { avatar = a; x = true; } Runnable r = changed; if (x && r != null) r.run(); }
  /** No picture is 20 zero bytes. */
  static String hex(byte[] b) { if (b.length != 20) return ""; StringBuilder s = new StringBuilder(); int any = 0; for (byte x : b) { any |= x; s.append(String.format("%02x", x)); } return any == 0 ? "" : s.toString(); }
}
