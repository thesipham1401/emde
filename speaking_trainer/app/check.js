// The sound and microphone check in Settings: what the results mean and what to do. Each piece of advice is [English, Vietnamese].

export const iosVersion = ua => { const m = /OS (\d+)[_.](\d+)/.exec(ua); return /iPhone|iPad|iPod/.test(ua) && m ? `${m[1]}.${m[2]}` : null; };

const SILENT = ['If you heard nothing: turn off silent mode (on iPhone 15 and older, push the Ring/Silent switch on the side towards the screen so no orange shows), then turn the volume up.',
  'Nếu không nghe gì: tắt chế độ im lặng (iPhone 15 trở về trước: gạt nút Chuông/Im lặng ở cạnh máy về phía màn hình, không còn vạch cam), rồi tăng âm lượng.'];
const RESTART = ['Close Safari completely (swipe it away) and open the page again.', 'Tắt hẳn Safari (vuốt lên để đóng) rồi mở lại trang.'];
const NO_VOICE = ['Add an English voice: Settings → Accessibility → Spoken Content → Voices → English.', 'Thêm giọng tiếng Anh: Cài đặt → Trợ năng → Nội dung được đọc → Giọng nói → Tiếng Anh.'];
const DICTATION = ['Turn on Dictation: Settings → General → Keyboard → Enable Dictation. If it is greyed out, check Settings → Screen Time → Content & Privacy Restrictions → Allowed Apps → Siri & Dictation.',
  'Bật Đọc chính tả: Cài đặt → Cài đặt chung → Bàn phím → Bật Đọc chính tả. Nếu bị mờ, xem Cài đặt → Thời gian sử dụng → Giới hạn nội dung & quyền riêng tư → Ứng dụng được phép → Siri & Đọc chính tả.'];
const MIC = ['Allow the microphone: in Safari tap aA → Website Settings → Microphone → Allow. Also check Settings → Apps → Safari → Microphone.',
  'Cho phép micro: trong Safari bấm aA → Cài đặt trang web → Micro → Cho phép. Xem thêm Cài đặt → Ứng dụng → Safari → Micro.'];
const BUSY = ['Another app is using the microphone. End any call or recording and try again.', 'Ứng dụng khác đang dùng micro. Tắt cuộc gọi hoặc ghi âm khác rồi thử lại.'];
const NET = ['Speech recognition needs the internet. Check Wi‑Fi or mobile data.', 'Nhận giọng nói cần internet. Kiểm tra Wi‑Fi hoặc 4G.'];
const UPDATE = ['No speech recognition here. If you opened the app from a Home Screen icon, open the link in Safari instead (or remove the icon and add it again with “Open as Web App” off). Otherwise use Safari and update iOS.',
  'Ở đây không có nhận giọng nói. Nếu bạn mở ứng dụng từ biểu tượng trên màn hình chính, hãy mở đường link bằng Safari (hoặc xoá biểu tượng rồi thêm lại, tắt “Mở dưới dạng ứng dụng web”). Nếu không, dùng Safari và cập nhật iOS.'];
const QUIET = ['The microphone worked but heard no words. Speak louder and closer, and don’t cover the bottom of the phone.', 'Micro hoạt động nhưng không nghe ra chữ. Nói to và gần hơn, đừng che đáy điện thoại.'];

// voice: 'ended' | 'no-start' | 'error:<code>'.  heard: 'none' | 'words' | 'silent' | 'error:<code>'.  english: number of English voices.
export function advice({ english, voice, heard }) {
  const out = [];
  if (english === 0) out.push(NO_VOICE);
  if (voice === 'ended') out.push(SILENT);
  else if (voice) out.push(SILENT, RESTART);
  if (heard === 'none') out.push(UPDATE);
  else if (heard === 'silent') out.push(QUIET);
  else if (heard === 'error:service-not-allowed') out.push(DICTATION, RESTART);
  else if (heard === 'error:not-allowed') out.push(MIC, DICTATION);
  else if (heard === 'error:audio-capture') out.push(BUSY);
  else if (heard === 'error:network') out.push(NET);
  else if (heard?.startsWith('error:')) out.push(DICTATION, RESTART);
  return out;
}

export const voiceResult = v => v === 'ended' ? 'The voice played to the end.' : v === 'no-start' ? 'The voice did not start.' : `The voice failed (${v.slice(6)}).`;
export const heardResult = (h, text) => h === 'words' ? `The microphone heard: “${text}”.` : h === 'none' ? 'No speech recognition in this browser.' : h === 'silent' ? 'The microphone heard no words.' : `Speech recognition failed (${h.slice(6)}).`;
