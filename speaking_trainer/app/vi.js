import { COURSE } from './course.js';
import { PACKS } from './lessons.js';
import * as DENTAL from './dental-vi.js';
import { cleanWord } from './score.js';

// Vietnamese meanings, shown only when the learner asks. Words are translated as they are used in the lessons.

// One block per lesson, one line per text: 6 sentences; 4 exchanges (other person, you); the question, 3 hints and the sample answer.
const BLOCKS = `
Chào, tôi vừa vào đội firmware.
Tôi làm phần mềm nhúng cho ô tô.
Ngôn ngữ chính của tôi là C.
Tôi đã làm việc này được vài năm.
Hiện tại tôi đang học về driver truyền thông.
Tôi rất mong được làm việc với tất cả mọi người.
Chào! Hình như chúng ta chưa gặp nhau. Bạn là người mới à?
Vâng, tôi bắt đầu ở đội firmware tuần này.
Rất vui được gặp bạn. Trước đây bạn làm gì?
Tôi làm phần mềm cho bộ điều khiển.
Thú vị đấy. Ở đây bạn sẽ làm gì?
Tôi sẽ bắt đầu với driver cho bo cảm biến.
Tuyệt. Cần gì cứ nói tôi nhé.
Cảm ơn bạn, chắc tôi sẽ có vài câu hỏi.
Bạn là ai, và công việc của bạn là gì?
vai trò của bạn
bạn đang xây dựng cái gì
bạn thích điều gì ở việc đó
Tôi là kỹ sư phần mềm nhúng. Tôi viết code cấp thấp để con chip giao tiếp được với các linh kiện xung quanh. Hiện tại tôi đang học thêm về driver. Tôi thích việc này vì có thể thấy kết quả trên bo mạch thật.

Hôm qua tôi đã hoàn thành các bài test driver.
Hôm nay tôi sẽ bắt đầu phần cấu hình.
Hiện tại tôi không bị vướng gì.
Tôi vẫn đang chờ phần cứng mới.
Bản build bị lỗi trên hai nền tảng đích.
Chắc tôi sẽ xong trước cuối ngày.
Chào buổi sáng. Hôm qua bạn đã làm gì?
Tôi đã sửa hai lỗi và cập nhật các unit test.
Còn kế hoạch hôm nay thì sao?
Hôm nay tôi sẽ test các thay đổi trên bo mạch thật.
Có gì đang cản trở bạn không?
Có, tôi cần được dùng bàn test.
Tôi sẽ sắp xếp. Khi nào bạn cần?
Chiều nay thì tuyệt vời, cảm ơn bạn.
Hôm qua bạn đã làm gì, và hôm nay bạn sẽ làm gì?
một việc đã xong
một việc cho hôm nay
một điều đang cản trở, hoặc không có
Hôm qua tôi đã xử lý xong các góp ý review và merge nhánh của mình. Hôm nay tôi sẽ bắt đầu test trên phần cứng. Hiện tôi không bị vướng gì, nhưng sáng mai tôi sẽ cần bàn test.

Bạn có rảnh một phút để xem cái này không?
Tôi đang bị kẹt ở một vấn đề lạ.
Bạn giải thích từng bước hàm này cho tôi được không?
Tôi đã kiểm tra log và các cài đặt rồi.
Nếu là bạn thì bạn sẽ thử gì tiếp theo?
Hợp lý đấy, cảm ơn bạn đã giúp.
Chào, có chuyện gì thế?
Bạn có vài phút không? Tôi đang bị kẹt.
Được chứ. Vấn đề là gì?
Chương trình dừng ngay sau khi thiết lập clock.
Đến giờ bạn đã thử những gì?
Tôi đã chạy từng bước qua code và kiểm tra các thanh ghi.
Bạn đã xem watchdog chưa?
Chưa, tôi không nghĩ tới nó. Tôi sẽ kiểm tra.
Hãy kể về một lần bạn bị kẹt. Bạn đã giải quyết thế nào?
vấn đề là gì
bạn đã thử gì
cách nào hiệu quả
Tháng trước chương trình của tôi cứ bị reset mà không rõ lý do. Tôi kiểm tra code nhiều lần nhưng không tìm thấy gì. Rồi một đồng nghiệp bảo tôi xem watchdog. Thời gian chờ quá ngắn, nên tôi đổi lại và vấn đề biến mất.

Hệ thống bị treo khi bộ đệm đầy.
Nó chỉ xảy ra khoảng một lần trong mười lần chạy.
Tôi có thể tái hiện lỗi trên bo của mình.
Tôi nghĩ đây là vấn đề về thời gian.
Nguyên nhân gốc là thiếu một bước kiểm tra.
Bản sửa nhỏ thôi, nhưng chúng ta phải test kỹ.
Có tin gì về lỗi treo chưa?
Có, giờ tôi đã tái hiện được nó.
Tốt. Nguyên nhân là gì?
Hai task cùng ghi vào một bộ đệm.
Bạn sẽ sửa nó thế nào?
Tôi sẽ bảo vệ bộ đệm bằng một khóa.
Khi nào tôi test được?
Sáng mai tôi sẽ gửi bạn một bản build.
Hãy mô tả một lỗi mà bạn đã sửa. Nguyên nhân là gì?
người dùng thấy gì
nguyên nhân gốc
cách sửa
Chúng tôi từng có lỗi là thỉnh thoảng bị mất một bản tin. Nó chỉ xảy ra khi bus bận. Nguyên nhân là một ngắt đã xóa cờ quá sớm. Tôi chuyển chỗ một dòng code và thêm test cho trường hợp đó.

Bạn review giúp pull request của tôi được không?
Tôi đã để lại vài góp ý trên code của bạn.
Mình đặt tên biến này rõ hơn được không?
Hàm này làm quá nhiều việc.
Phát hiện hay đấy, tôi sẽ sửa.
Tôi thấy ổn rồi, bạn merge được rồi.
Tôi đã xem thay đổi của bạn. Nhìn chung là tốt.
Cảm ơn bạn đã review nhanh.
Tôi có một câu hỏi. Tại sao bạn sao chép bộ đệm?
Vì ngắt có thể thay đổi nó bất cứ lúc nào.
Tôi hiểu rồi. Bạn thêm chú thích về điều đó được không?
Được chứ, tôi sẽ giải thích trong code.
Và chưa có test cho trường hợp lỗi.
Bạn nói đúng, hôm nay tôi sẽ thêm một cái.
Thế nào là một buổi review code tốt?
cần xem những gì
nói sao cho lịch sự
vì sao nó có ích
Một review tốt thì nhanh, tử tế và cụ thể. Tôi xem logic trước, rồi đến tên gọi và phong cách. Tôi đặt câu hỏi thay vì ra lệnh. Review cũng giúp cả đội, vì sau đó có hai người hiểu đoạn code.

Mọi người nghe tôi rõ không?
Xin lỗi, nãy tôi để tắt tiếng.
Để tôi chia sẻ màn hình.
Tiếng của bạn hơi bị ngắt quãng.
Bạn nói lại giúp tôi được không?
Tôi phải rời đi sớm vài phút.
Chào bạn. Bạn có nghe chúng tôi không?
Có, tôi nghe bạn rất rõ.
Chúng tôi chưa thấy màn hình của bạn.
Chờ một chút, tôi sẽ chia sẻ lại.
Giờ thấy rồi. Mời bạn tiếp tục.
Cảm ơn. Slide này cho thấy kết quả test.
Bạn phóng to chữ lên được không?
Tất nhiên. Giờ đỡ hơn chưa?
Bạn thích họp trực tuyến hay họp trực tiếp hơn? Tại sao?
lựa chọn của bạn
một ưu điểm
một vấn đề
Tôi thích họp trực tuyến cho các cập nhật ngắn vì tiết kiệm thời gian. Nhưng với chủ đề khó, tôi thích ngồi cùng nhau trong một phòng. Như vậy dễ vẽ lên bảng và dễ thấy mọi người có hiểu không.

Bo mạch này điều khiển động cơ cửa sổ.
Con chip chính nằm ở giữa.
Nó giao tiếp với cảm biến qua một bus nối tiếp.
Bộ nguồn ở bên trái.
Đầu nối này đi tới ắc quy.
Đèn xanh cho biết bo mạch đang chạy.
Bo mạch này làm gì?
Nó đọc các cảm biến và điều khiển một động cơ.
Còn con chip to này là gì?
Đó là vi điều khiển. Nó chạy phần mềm của chúng tôi.
Nó giao tiếp với phần còn lại của xe thế nào?
Nó dùng đầu nối bus ở bên phải.
Nếu nó quá nóng thì sao?
Phần mềm sẽ giảm công suất và báo lỗi.
Hãy mô tả một bo mạch hoặc thiết bị mà bạn biết rõ.
nó làm gì
các bộ phận chính
chúng được kết nối thế nào
Bo mạch trên bàn tôi điều khiển một động cơ nhỏ. Ở giữa có một vi điều khiển. Một chip driver bên cạnh đóng ngắt dòng điện. Cũng có một cảm biến nhiệt độ. Nếu động cơ quá nóng, phần mềm sẽ cho nó chạy chậm lại.

Tôi cần khoảng ba ngày cho việc này.
Còn tùy vào phần cứng.
Phần nhiều rủi ro là khâu tích hợp.
Cho chắc thì tôi xin nói là thứ Sáu.
Chúng ta hơi chậm so với lịch.
Nếu ngày thay đổi, tôi sẽ báo bạn sớm.
Driver mới sẽ mất bao lâu?
Tôi nghĩ sẽ mất khoảng hai tuần.
Lâu đấy. Mình làm nhanh hơn được không?
Chúng ta có thể bỏ một tính năng và tiết kiệm ba ngày.
Rủi ro lớn nhất là gì?
Con chip mới có thể về muộn hơn kế hoạch.
Được rồi. Khi nào bạn biết rõ hơn?
Tôi có thể cập nhật cho bạn vào thứ Năm.
Bạn ước lượng thời gian cho một công việc như thế nào?
chia nhỏ nó ra
những điều chưa biết
thời gian dự phòng
Đầu tiên tôi chia công việc thành các phần nhỏ và ước lượng từng phần. Rồi tôi tìm những điều mình chưa biết, vì chúng tốn thời gian nhất. Tôi luôn cộng thêm thời gian để test. Nếu có gì thay đổi, tôi báo cho đội sớm.

Tối qua tất cả unit test đều qua.
Ba test bị lỗi trên phiên bản mới.
Kết quả nằm trong thư mục dùng chung.
Chúng tôi đã phủ chín mươi phần trăm code.
Lỗi này không liên quan đến thay đổi của tôi.
Chúng ta cần chạy lại bài test dài.
Lần chạy test thế nào rồi?
Hầu hết các test đều qua, nhưng có hai cái bị lỗi.
Các lỗi đó có nghiêm trọng không?
Một lỗi nghiêm trọng. Lỗi kia là do chính bài test.
Tuần trước bài test đó có qua không?
Có, nên chắc một thay đổi gần đây đã làm hỏng nó.
Bạn đề xuất thế nào?
Chúng ta nên dừng phát hành cho đến khi sửa xong.
Bạn làm sao để chắc chắn code của mình chạy đúng?
các loại test
test trên phần cứng
bạn tự động hóa những gì
Tôi viết test nhỏ cho từng hàm và chạy trên máy tính. Sau đó tôi test phần mềm trên bo mạch thật, vì thời gian ở đó khác. Mỗi đêm máy chủ build chạy lại tất cả, nên chúng tôi tìm ra vấn đề rất nhanh.

Xin lỗi, tôi chưa nghe kịp phần cuối.
Chính xác thì "ổn định" ý bạn là gì?
Để tôi kiểm tra xem mình có hiểu đúng ý bạn không.
Bạn muốn có nó trước hay sau khi phát hành?
Bạn cho tôi một ví dụ được không?
Vậy mục tiêu chính là khởi động nhanh hơn.
Chúng tôi cần hệ thống phản ứng nhanh hơn.
Bạn cho tôi biết nó cần nhanh đến mức nào được không?
À, người lái không được nhận ra độ trễ nào.
Vậy một phần mười giây là chấp nhận được phải không?
Đúng, nghe hợp lý đấy.
Nó có tính cả thời gian sau khi khởi động nguội không?
Không, chỉ tính lúc hoạt động bình thường.
Cảm ơn, tôi sẽ ghi lại và gửi cho bạn.
Bạn làm gì khi không hiểu ai đó trong cuộc họp?
bạn nói gì
bạn kiểm tra lại thế nào
sau đó bạn làm gì
Tôi hỏi ngay, vì để lâu sẽ khó hỏi hơn. Tôi nói là mình chưa nghe kịp và nhờ người đó nhắc lại. Rồi tôi nói lại bằng lời của mình. Sau cuộc họp tôi gửi một bản tóm tắt ngắn, để mọi người có thể sửa nếu sai.

Yêu cầu này chưa đủ rõ.
Làm sao chúng ta kiểm chứng điều này bằng test?
Hai yêu cầu này mâu thuẫn với nhau.
Tuần trước khách hàng đã đổi giới hạn.
Mỗi yêu cầu cần ít nhất một bài test.
Chúng ta hãy thống nhất cách diễn đạt chính xác.
Bạn đã đọc các yêu cầu mới chưa?
Rồi, và tôi có hai câu hỏi về chúng.
Bạn cứ hỏi đi.
Yêu cầu đầu tiên không nói chuyện gì xảy ra sau khi có lỗi.
Ý hay. Hệ thống phải tắt động cơ.
Vậy nhờ bạn thêm điều đó và thời gian tối đa.
Được. Còn câu hỏi thứ hai?
Chúng ta nên test giới hạn ở nhiệt độ thấp thế nào?
Tại sao yêu cầu rõ ràng lại quan trọng?
thiếu chúng thì điều gì sai
một ví dụ
thế nào là một yêu cầu tốt
Nếu yêu cầu không rõ, mỗi người sẽ làm ra một thứ khác nhau. Ví dụ, từ "nhanh" chẳng có nghĩa gì cho đến khi bạn thêm con số. Một yêu cầu tốt chỉ nói một điều, và bạn test được nó. Nó tiết kiệm rất nhiều thời gian ở cuối dự án.

Đặt một điểm dừng ở đầu vòng lặp.
Con trỏ bị rỗng ở bước này.
Hãy so sánh nó với phiên bản tốt gần nhất.
Bạn đo tín hiệu bằng máy hiện sóng được không?
Thanh ghi vẫn giữ giá trị reset.
Nó chạy được khi tôi giảm tốc độ clock.
Vậy cảm biến không gửi gì cả à?
Đúng, bộ đệm nhận vẫn rỗng.
Có tín hiệu clock không?
Có, tôi thấy nó trên máy hiện sóng.
Vậy có thể chân chip select bị sai.
Ý hay đấy. Tôi sẽ đo chân đó ngay.
Bạn thấy gì?
Nó không bao giờ xuống mức thấp. Chân này bị đặt sai chế độ.
Bạn tìm một lỗi khó như thế nào, từng bước một?
tái hiện lỗi
khoanh vùng
chứng minh bản sửa đúng
Đầu tiên tôi cố tái hiện được lỗi mỗi lần chạy. Rồi tôi thu nhỏ vấn đề bằng cách bỏ bớt từng thứ cho đến khi chỉ còn phần quan trọng. Mỗi lần tôi chỉ đổi một thứ và ghi lại kết quả. Khi có bản sửa, tôi test nó nhiều lần.

Chúng tôi hoàn thành bài test trễ một tiếng.
Bo mạch dừng sau mười phút.
Tôi thay dây cáp và bắt đầu lại.
Không ai để ý cảnh báo trong log.
Cô ấy đã giải thích vấn đề cho khách hàng.
Cuối cùng, mọi thứ chạy đúng như mong đợi.
Bài test hôm qua thế nào?
Ban đầu thì tốt, nhưng sau đó mất nguồn.
Ôi không. Các bạn đã làm gì?
Chúng tôi kiểm tra nguồn và thay một cầu chì.
Các bạn có hoàn thành bài test không?
Có, chúng tôi làm lại và thu thập đủ dữ liệu.
Làm tốt lắm. Còn chuyện gì khác không?
Chúng tôi phát hiện một đầu nối bị hỏng.
Hãy kể về một ngày làm việc không diễn ra như kế hoạch.
bạn đã định làm gì
chuyện gì đã xảy ra
kết thúc thế nào
Tuần trước tôi định test một driver mới. Buổi sáng bộ debug ngừng hoạt động, nên tôi mất hai tiếng. Tôi mượn một cái khác của đồng nghiệp. Buổi chiều mọi thứ đều chạy, và chúng tôi xong ngay trước sáu giờ.

Để tôi giải thích đơn giản thế này.
Ngắt giống như một cuộc điện thoại giữa bữa tối.
Bộ đệm giữ dữ liệu cho đến khi chúng ta dùng được.
Khác biệt chính là tốc độ.
Nói cách khác, nó tự kiểm tra chính mình.
Đến đây bạn có hiểu không?
Ai cũng nói về watchdog. Nó là gì vậy?
Đó là bộ đếm thời gian để kiểm tra phần mềm còn sống không.
Nếu phần mềm không còn sống thì sao?
Khi đó watchdog khởi động lại toàn bộ hệ thống.
Vậy khách hàng không nhận ra gì à?
Thường là không, vì khởi động lại rất nhanh.
Giờ tôi hiểu rồi. Nó có đắt không?
Không, nó đã có sẵn trong chip.
Hãy giải thích một thuật ngữ kỹ thuật cho người không phải kỹ sư.
một định nghĩa đơn giản
một phép so sánh
vì sao nó quan trọng
Một chiếc xe có nhiều máy tính nhỏ, và chúng cần nói chuyện với nhau. Chúng dùng chung một cặp dây, chúng tôi gọi là bus. Nó giống như một nhóm chat. Ai cũng thấy mọi tin nhắn, nhưng chỉ đúng người cần trả lời mới trả lời.

Cuối tuần của bạn thế nào?
Tôi dành thời gian cho gia đình.
Bạn muốn đi uống cà phê không?
Sáng nay kẹt xe kinh khủng.
Bạn đã thử quán ăn trưa mới chưa?
Hẹn gặp bạn ngày mai, chúc buổi tối vui vẻ.
Chào buổi sáng! Cuối tuần của bạn thế nào?
Rất tuyệt. Chúng tôi đã đi biển.
Thích quá. Thời tiết có đẹp không?
Thứ Bảy trời mưa, nhưng Chủ nhật thì tuyệt vời.
Bạn may thật. Tôi thì phải sơn bếp.
Nghe vất vả đấy. Bạn làm xong chưa?
Gần xong. Tôi vẫn cần thêm một ngày nữa.
Chúc may mắn nhé. Bạn uống cà phê không?
Cuối tuần trước bạn đã làm gì?
bạn đã ở đâu
ai đi cùng bạn
điều thích nhất
Cuối tuần trước khá yên tĩnh. Thứ Bảy tôi dọn nhà và nấu bữa tối cho gia đình. Chủ nhật chúng tôi đến thăm vài người bạn. Con của họ chơi ngoài sân trong lúc chúng tôi nói chuyện. Tất nhiên, thích nhất là đồ ăn.

Tôi muốn đề xuất một cách khác.
Nếu chúng ta dùng bộ đệm nhỏ hơn thì sao?
Chúng ta có thể chia cái này thành hai mô-đun.
Lợi ích là chúng ta test riêng nó được.
Chúng ta sẽ tốn thêm khoảng một ngày.
Tôi sẵn sàng nghe các ý kiến khác.
Vậy kế hoạch là một mô-đun lớn. Ai có ý kiến gì không?
Nếu chúng ta chia nó làm hai phần thì sao?
Vì sao cách đó tốt hơn?
Chúng ta có thể test phần logic mà không cần phần cứng.
Nó có tốn thêm bộ nhớ không?
Một chút, nhưng chúng ta vẫn đủ chỗ.
Được. Bạn cho tôi xem một ví dụ nhỏ được không?
Được, tôi sẽ chuẩn bị một cái cho cuộc họp tới.
Bạn muốn cải thiện điều gì trong cách làm việc của đội?
vấn đề hiện nay
ý tưởng của bạn
lợi ích
Ở đội tôi, nhiều vấn đề được phát hiện quá muộn. Tôi muốn test trên phần cứng thật mỗi ngày, không chỉ trước khi phát hành. Chúng tôi có thể nối một bo mạch với máy chủ build. Sẽ mất một tuần chuẩn bị, nhưng tiết kiệm được nhiều hơn thế.

Tôi hiểu ý bạn, nhưng tôi có một lo ngại.
Tôi không chắc cách đó sẽ hiệu quả.
Chúng ta đã tính đến trường hợp xấu nhất chưa?
Tôi nhìn nhận hơi khác một chút.
Có lẽ chúng ta tìm được một giải pháp ở giữa.
Hãy thử cả hai và so sánh các con số.
Tôi nghĩ lần này mình nên bỏ qua review.
Tôi hiểu, nhưng tôi nghĩ như vậy rủi ro.
Chúng ta thực sự không có thời gian.
Nếu chúng ta chỉ review các hàm an toàn thì sao?
Vậy vẫn mất nửa ngày.
Đúng, nhưng một lỗi trên xe sẽ khiến ta mất nhiều tuần.
Được rồi, bạn thuyết phục được tôi.
Cảm ơn. Tôi có thể bắt đầu review ngay bây giờ.
Làm sao để bất đồng với ai đó ở chỗ làm mà không cãi nhau?
lắng nghe trước
dùng dữ kiện
tìm điểm dung hòa
Đầu tiên tôi lắng nghe và cho thấy mình hiểu ý kiến kia. Rồi tôi giải thích lo ngại của mình bằng dữ kiện, không phải cảm xúc. Tôi cố nói "nhưng" ít hơn và hỏi nhiều hơn. Nếu vẫn bất đồng, chúng tôi có thể thử cả hai ý tưởng và xem kết quả.

Tôi sẽ gửi bạn một bản tóm tắt nhanh.
Bạn có nhận được email hôm thứ Hai của tôi không?
Tôi quên đính kèm tệp.
Vui lòng trả lời trước cuối tuần.
Tôi đã gửi kèm tin nhắn cho quản lý của bạn.
Nếu thiếu gì thì cho tôi biết nhé.
Xin chào, tôi có thể giúp gì?
Tôi gọi về email tôi đã gửi hôm thứ Hai.
Xin lỗi, hình như tôi chưa nhận được.
Không sao, tôi có thể gửi lại ngay bây giờ.
Cảm ơn. Email nói về việc gì vậy?
Chúng tôi cần bảng dữ liệu mới của cảm biến bên bạn.
Tôi sẽ tìm. Có gấp không?
Có, chúng tôi cần nó trước buổi review hôm thứ Năm.
Khi nào gọi điện tốt hơn viết email?
việc gấp
chủ đề khó
làm gì sau cuộc gọi
Tôi gọi khi có việc gấp hoặc khó giải thích. Một cuộc gọi năm phút có thể thay cho mười email. Nhưng người ta hay quên điều mình nói, nên sau cuộc gọi tôi viết một bản tóm tắt ngắn. Với câu hỏi đơn giản, tôi vẫn thích nhắn tin hơn.

Cảm ơn anh chị đã dành thời gian hôm nay.
Chúng tôi đã tìm ra nguyên nhân của vấn đề.
Chúng tôi xin lỗi vì sự phiền phức này.
Anh chị sẽ nhận được bản cập nhật trong tháng này.
Chúng tôi có thể giúp gì thêm không?
Tôi sẽ phản hồi anh chị khi có câu trả lời.
Chúng tôi vẫn thấy lỗi trên mười chiếc xe.
Tôi rất tiếc khi nghe vậy. Các xe đó dùng phiên bản nào?
Phiên bản các bạn gửi tháng trước.
Chúng tôi đã sửa lỗi này ở phiên bản sau đó.
Sao không ai báo cho chúng tôi?
Anh chị nói đúng, đáng lẽ chúng tôi phải báo sớm hơn.
Vậy giờ thế nào?
Hôm nay tôi sẽ gửi phiên bản mới kèm hướng dẫn.
Bạn nói chuyện với khách hàng đang không hài lòng thế nào?
giữ bình tĩnh
xin lỗi
đưa ra bước tiếp theo rõ ràng
Tôi giữ bình tĩnh và để khách hàng nói hết. Rồi tôi xin lỗi và nhắc lại vấn đề, để họ biết tôi đã lắng nghe. Tôi không hứa những điều mình không kiểm soát được. Cuối cùng, tôi đưa ra một bước tiếp theo rõ ràng và một ngày cụ thể.

Hôm nay tôi muốn giới thiệu thiết kế mới của chúng tôi.
Hãy bắt đầu với bức tranh tổng thể.
Lớp này che giấu phần cứng khỏi ứng dụng.
Bây giờ chúng ta sang slide tiếp theo.
Tôi sẽ quay lại câu hỏi đó sau.
Tóm lại, thiết kế này đơn giản và dễ test.
Cảm ơn. Tại sao bạn cần thêm một lớp?
Nó cho phép chúng tôi đổi chip mà không phải đổi ứng dụng.
Vậy có làm nó chậm hơn không?
Chúng tôi đã đo, và khác biệt rất nhỏ.
Còn về an toàn thì sao?
Mỗi lớp kiểm tra đầu vào của mình và báo lỗi.
Khi nào phiên bản đầu tiên sẵn sàng?
Chúng tôi dự định giới thiệu phiên bản đầu vào tháng tới.
Hãy trình bày một dự án trong một phút.
vấn đề
giải pháp của bạn
kết quả
Phần mềm cũ của chúng tôi khó chuyển sang chip mới. Vì vậy chúng tôi đặt một lớp mỏng giữa phần cứng và ứng dụng. Giờ chúng tôi chỉ cần thay lớp đó. Tháng trước chúng tôi đã chuyển sang chip mới, và chỉ mất hai tuần thay vì ba tháng.

Hàm này rất quan trọng về an toàn.
Hệ thống phải nhanh chóng về trạng thái an toàn.
Chúng tôi kiểm tra mọi giá trị trước khi dùng.
Một lỗi đơn lẻ không được gây ra tai nạn.
Chúng ta nên ghi lại mọi quyết định.
Động cơ sẽ tắt nếu cảm biến hỏng.
Nếu cảm biến bị hỏng thì sao?
Phần mềm phát hiện lỗi và dừng động cơ.
Nó phát hiện lỗi bằng cách nào?
Nó so sánh giá trị của hai cảm biến.
Nếu cả hai cùng cho một giá trị sai thì sao?
Khi đó chúng tôi kiểm tra xem giá trị đó có thể xảy ra không.
Động cơ dừng nhanh đến mức nào?
Nó dừng trong chưa đến nửa giây.
Tại sao an toàn lại quan trọng trong phần mềm ô tô?
điều gì có thể xảy ra
bạn giảm rủi ro thế nào
trách nhiệm của bạn
Lỗi trên điện thoại thì khó chịu, nhưng lỗi trên xe có thể làm người ta bị thương. Vì vậy chúng tôi kiểm tra mọi đầu vào và tính trước việc linh kiện hỏng. Chúng tôi cũng review code cẩn thận. Là kỹ sư, tôi thấy mình có trách nhiệm với từng dòng code mình viết.

Ưu tiên hàng đầu tuần này là gì?
Hãy chuyển việc đó sang sprint sau.
Ai nhận việc này được?
Hiện tôi đang có quá nhiều việc.
Tôi có thể xong báo cáo trước thứ Tư.
Chúng ta kiểm tra tiến độ vào thứ Sáu được không?
Bạn muốn làm việc gì?
Tôi muốn hoàn thành driver động cơ trước.
Bạn nhận thêm việc màn hình hiển thị được không?
Tôi e là như vậy quá nhiều cho một sprint.
Hợp lý. Ai có thể giúp?
Có lẽ chúng ta chia việc đó cho hai người.
Ý hay. Còn gì nữa không?
Có, nhờ bạn chừa chút thời gian để sửa lỗi.
Bạn lên kế hoạch cho tuần làm việc thế nào?
bạn lên kế hoạch khi nào
bạn chọn việc thế nào
bạn xử lý chuyện bất ngờ thế nào
Sáng thứ Hai tôi viết ra mọi việc cần làm. Rồi tôi chọn ba việc quan trọng và đặt lên đầu. Tôi để trống chiều thứ Sáu vì luôn có chuyện bất ngờ. Cuối tuần, tôi kiểm tra xem mình đã xong những gì.

Việc bàn giao sẽ trễ một tuần.
Lý do chính là vấn đề phần cứng.
Chúng tôi có kế hoạch để bắt kịp tiến độ.
Chúng tôi có thể giao các chức năng cơ bản đúng hạn.
Tôi chịu trách nhiệm về sự chậm trễ này.
Đây là những điều chúng tôi sẽ làm khác đi.
Chúng ta vẫn kịp cho thứ Sáu chứ?
Không, tôi xin lỗi, chúng tôi cần thêm ba ngày.
Chuyện gì đã xảy ra?
Chúng tôi phát hiện một lỗi nghiêm trọng trong bài test cuối.
Thứ Sáu các bạn giao được gì không?
Được, mọi thứ trừ chức năng chẩn đoán mới.
Được. Lần sau làm sao để tránh chuyện này?
Chúng ta nên test trên phần cứng thật sớm hơn nhiều.
Bạn báo tin xấu ở chỗ làm thế nào?
báo sớm cho mọi người
giải thích lý do
đưa ra kế hoạch
Tôi báo tin xấu càng sớm càng tốt, vì mọi người vẫn còn kịp xoay xở. Tôi nói thẳng và giải thích lý do trong một câu. Tôi không đổ lỗi cho người khác. Rồi tôi đưa ra kế hoạch, để cuộc nói chuyện tập trung vào bước tiếp theo.

Đầu tiên, hãy cài các công cụ trong danh sách này.
Sau đó mở dự án và build nó.
Nếu bạn thấy lỗi, hãy kiểm tra đường dẫn.
Hãy cẩn thận với cài đặt này.
Bạn tự thử đi, tôi sẽ quan sát.
Bạn sẽ quen với nó rất nhanh thôi.
Tôi không build được dự án. Sai ở đâu vậy?
Để tôi xem. Bạn đã cài trình biên dịch chưa?
Rồi, nhưng nó báo không tìm thấy tệp.
Vậy chắc đường dẫn chưa đúng.
Tôi đổi nó ở đâu?
Mở phần cài đặt và tìm mục công cụ.
Giờ chạy được rồi! Tiếp theo là gì?
Tiếp theo, hãy kết nối bo mạch và nạp chương trình.
Hãy giải thích cách làm một việc đơn giản, từng bước một.
đầu tiên
sau đó
cuối cùng
Để nạp chương trình vào bo mạch, đầu tiên hãy nối bộ debug và bật nguồn. Sau đó mở dự án và build. Tiếp theo, nhấn nút nạp và chờ vài giây. Cuối cùng, kiểm tra xem đèn xanh có đang nhấp nháy không.

Con chip này nhanh hơn nhưng đắt hơn.
Lựa chọn thứ hai tốn ít điện hơn nhiều.
Cả hai lựa chọn đều đáp ứng yêu cầu.
Nhược điểm lớn nhất là giá.
Mặt khác, nó dễ dùng hơn.
Tôi sẽ chọn cái đầu tiên.
Bạn thích con chip nào hơn?
Tôi thích con nhỏ hơn.
Nhưng con lớn có nhiều bộ nhớ hơn.
Đúng vậy, nhưng chúng ta chỉ cần một nửa.
Còn giá thì sao?
Con nhỏ hơn rẻ hơn khoảng ba mươi phần trăm.
Nếu sau này cần thêm bộ nhớ thì sao?
Có một phiên bản lớn hơn với cùng sơ đồ chân.
Hãy so sánh hai công cụ hoặc ngôn ngữ mà bạn dùng.
điểm giống nhau
điểm khác nhau
bạn chọn cái nào, và khi nào
Tôi dùng cả C và Python. C nhanh và cho tôi toàn quyền kiểm soát, nên tôi dùng nó trên chip. Python chậm hơn, nhưng tôi viết được một script trong mười phút. Với sản phẩm tôi chọn C, còn với test thì tôi gần như luôn chọn Python.

Nhiệt độ tăng chậm sau khi khởi động.
Dòng điện giảm khi động cơ dừng.
Có một đỉnh nhọn sau hai giây.
Tải luôn ở dưới bảy mươi phần trăm.
Đường màu xanh dương cho thấy giá trị thật.
Ở đây chúng ta thấy rõ sự khác biệt.
Tôi đang xem cái gì đây?
Biểu đồ này cho thấy dòng điện của động cơ.
Tại sao có một đỉnh lúc bắt đầu?
Động cơ cần nhiều công suất hơn để bắt đầu quay.
Còn phần bên phải này?
Ở đây tải đã được bỏ ra, nên dòng điện giảm.
Cái đỉnh đó có phải là vấn đề không?
Không, nó vẫn thấp hơn giới hạn nhiều.
Hãy mô tả một điều đã thay đổi trong vài năm qua.
trước đây nó thế nào
bây giờ nó thế nào
vì sao nó thay đổi
Ô tô đã thay đổi rất nhiều trong mười năm qua. Trước đây hầu hết chức năng là cơ khí. Ngày nay phần mềm điều khiển gần như mọi thứ, từ phanh đến đèn. Lượng code tăng rất nhanh, và nhu cầu test kỹ cũng vậy.

Tôi đã làm việc với nhiều loại vi điều khiển khác nhau.
Trong dự án gần nhất, tôi đã viết driver động cơ.
Tôi phụ trách chiến lược test.
Điểm mạnh của tôi là giữ bình tĩnh khi bị áp lực.
Tôi đã học được nhiều từ sai lầm đó.
Tôi muốn phát triển trong lĩnh vực này.
Hãy kể về dự án gần nhất của bạn.
Tôi đã phát triển driver cho một bộ điều khiển trên xe.
Phần khó nhất là gì?
Yêu cầu thời gian rất chặt, và phần cứng thì mới.
Bạn đã giải quyết thế nào?
Tôi đo mọi thứ và cải thiện từng bước.
Vì sao bạn muốn vào công ty chúng tôi?
Tôi thích sản phẩm của công ty, và tôi muốn học thêm.
Bạn tự hào nhất về điều gì trong công việc?
hoàn cảnh
bạn đã làm gì
điều gì đã thay đổi
Tôi tự hào về một công cụ test nhỏ mà tôi đã làm. Trước đó, chúng tôi test từng bo mạch bằng tay, mất cả ngày. Tôi viết một script làm việc đó trong hai mươi phút. Giờ cả đội đều dùng nó, và chúng tôi tìm ra lỗi sớm hơn nhiều.

Câu hỏi hay đấy, để tôi suy nghĩ.
Tôi chưa dùng nó, nhưng tôi học nhanh.
Có lần tôi đã trễ một hạn chót quan trọng.
Tôi đã nói chuyện với quản lý và chúng tôi đổi kế hoạch.
Một ngày bình thường ở đây như thế nào?
Khi nào tôi có thể nhận được phản hồi?
Hãy kể về một sai lầm của bạn.
Có lần tôi phát hành một phiên bản mà chưa test đầy đủ.
Chuyện gì đã xảy ra?
Khách hàng phát hiện ra lỗi ngay trong ngày.
Và bạn đã học được gì?
Từ đó tôi luôn dùng một danh sách kiểm tra khi phát hành.
Câu trả lời tốt. Bạn có câu hỏi nào cho tôi không?
Có, đội mình chia sẻ kiến thức với nhau thế nào?
Điểm yếu lớn nhất của bạn là gì, và bạn đang làm gì để khắc phục?
một điểm yếu thật
một ví dụ
bây giờ bạn làm gì
Đôi khi tôi cố tự giải quyết vấn đề quá lâu. Có lần tôi mất hai ngày cho một việc mà đồng nghiệp đã biết sẵn. Giờ tôi đặt giới hạn. Nếu sau một tiếng vẫn bị kẹt, tôi sẽ hỏi ai đó. Cách này hiệu quả, và tôi học nhanh hơn.

Tôi đang đọc tài liệu hướng dẫn của con chip mới.
Tôi học tốt nhất khi tự mình thử.
Tôi mất một thời gian mới hiểu được điều này.
Bạn có biết khóa học nào hay về nó không?
Tôi luyện tập một chút mỗi ngày.
Giờ tôi thấy nó dễ hơn trước nhiều.
Năm nay bạn muốn học gì?
Tôi muốn hiểu hệ điều hành sâu hơn nhiều.
Lựa chọn tốt đấy. Bạn sẽ bắt đầu thế nào?
Tôi sẽ tự làm một hệ rất nhỏ cho bo mạch của mình.
Bạn có bao nhiêu thời gian?
Khoảng nửa tiếng mỗi tối.
Và tôi có thể giúp gì?
Mỗi tháng một lần chúng ta xem lại tiến bộ của tôi được không?
Hiện tại bạn đang học gì, và học thế nào?
chủ đề
bạn luyện tập thế nào
điều gì khó
Hiện tại tôi đang luyện nói tiếng Anh. Tôi tập mười lăm phút mỗi ngày, thường vào buổi tối. Giờ câu ngắn thì dễ rồi, nhưng tôi vẫn hay quên âm cuối của từ. Nói chậm giúp tôi rất nhiều.

Điều gì đã làm tốt trong dự án này?
Việc trao đổi của chúng ta đã cải thiện nhiều.
Chúng ta đã đánh giá thấp công sức cho việc test.
Lần sau chúng ta nên cho tester tham gia sớm hơn.
Tôi thực sự thích làm việc với đội này.
Hãy ghi lại những gì chúng ta đã học được.
Dự án đã xong. Bạn cảm thấy thế nào?
Tôi hài lòng với kết quả, nhưng nó khá căng thẳng.
Điều gì khiến nó căng thẳng?
Yêu cầu thay đổi ba lần khi gần kết thúc.
Chúng ta nên giữ lại điều gì?
Các cuộc họp ngắn hằng ngày rất có ích.
Và chúng ta nên thay đổi điều gì?
Chúng ta nên thống nhất các điểm quan trọng sớm hơn nhiều.
Hãy nghĩ về tháng vừa qua. Điều gì đã tốt, và bạn sẽ thay đổi gì?
một thành công
một vấn đề
một bước tiếp theo
Tháng này tôi luyện tập gần như mỗi ngày, và tôi tự hào về điều đó. Giờ tôi phát biểu nhiều hơn trong các cuộc họp. Vấn đề của tôi vẫn là nói quá nhanh khi hồi hộp. Tháng tới tôi muốn nói chậm lại và phát âm rõ hết từng từ.

Tất cả các bộ điều khiển dùng chung hai dây.
Mỗi bản tin có mã định danh riêng.
Số nhỏ nhất có mức ưu tiên cao nhất.
Tôi đã ghi lại lưu lượng trong mười phút.
Một nút đã ngừng gửi sau khi khởi động lại.
Tải của bus khoảng bốn mươi phần trăm.
Chúng ta đang bị mất bản tin trên bus. Bạn có thấy không?
Có, một nút im lặng sau một phút.
Dây nối có đúng không?
Tôi đã đo điện trở, và có vẻ đúng.
Vậy còn tốc độ bit thì sao?
Ý hay đấy, có thể bộ đó dùng tốc độ khác.
Làm sao chúng ta kiểm tra được?
Tôi sẽ đọc các cài đặt của nó rồi so sánh.
Hai thiết bị giao tiếp với nhau thế nào trong dự án của bạn?
kết nối
chúng gửi gì
điều gì có thể trục trặc
Trong dự án của tôi, cảm biến gửi giá trị mười lần mỗi giây. Bộ điều khiển đọc bản tin và kiểm tra xem nó có mới không. Nếu trong một khoảng ngắn không có gì đến, nó báo lỗi. Vấn đề thường gặp nhất là đầu nối bị lỏng.

Bảng dữ liệu liệt kê các giới hạn của con chip.
Chân này chịu được tối đa năm vôn.
Bảng ở trang này cho thấy các mốc thời gian.
Mất hai chu kỳ để đọc giá trị.
Tôi không tìm thấy bit này trong tài liệu hướng dẫn.
Ví dụ này dùng một phiên bản cũ hơn của con chip.
Bạn đang xem trang nào?
Trang có biểu đồ thời gian.
Thời gian dài nhất mà nó cho phép là bao nhiêu?
Nó ghi là con chip cần năm mươi micro giây.
Còn trong code thì chúng ta để bao nhiêu?
Chúng ta chỉ chờ hai mươi, nên như vậy là sai.
Ở nhiệt độ thấp có giống vậy không?
Không, có ghi chú về điều đó ở dưới bảng.
Bạn đọc một tài liệu kỹ thuật dài như thế nào?
bạn bắt đầu từ đâu
bạn bỏ qua gì
bạn ghi chú thế nào
Tôi không bao giờ đọc một tài liệu dài từ đầu đến cuối. Đầu tiên tôi xem mục lục và các hình. Rồi tôi tìm phần mình cần và đọc nó hai lần. Tôi ghi lại các con số quan trọng kèm số trang, để có thể tìm lại.

Ứng dụng không bao giờ chạm trực tiếp vào phần cứng.
Mỗi lớp chỉ giao tiếp với lớp ngay bên dưới.
Driver che giấu các chi tiết của con chip.
Chúng tôi sinh đoạn code này từ cấu hình.
Bạn không nên sửa các tệp được sinh ra.
Cùng một giao diện chạy được trên mọi con chip.
Tại sao có nhiều lớp như vậy?
Để chúng ta thay một lớp mà không đụng đến các lớp khác.
Code của tôi nằm ở đâu?
Code của bạn nằm ở lớp trên cùng.
Từ đó tôi đọc một chân bằng cách nào?
Bạn gọi giao diện, phần còn lại do driver làm.
Vậy ai viết driver?
Đội chúng tôi viết, và chúng tôi test nó trên mọi bo mạch.
Hãy mô tả cấu trúc của một phần mềm mà bạn biết.
những phần lớn nhất
mỗi phần làm gì
bạn thích điều gì ở nó
Phần mềm có ba lớp. Ở dưới cùng là các driver, chúng hiểu con chip. Ở giữa là các dịch vụ, ví dụ cho bộ nhớ và truyền thông. Ứng dụng nằm ở trên cùng. Tôi thích cấu trúc này vì khi đổi chip chỉ phải thay lớp dưới cùng.

Chúng ta chỉ còn ba kilobyte.
Bảng này chiếm quá nhiều chỗ.
Tôi nghĩ ngăn xếp quá nhỏ.
Cả hai bộ đệm đều lớn hơn mức cần thiết.
Thay vào đó, chúng ta có thể để phần chữ trong bộ nhớ flash.
Bộ xử lý bận gần như suốt thời gian.
Bản build báo chúng ta hết bộ nhớ. Chuyện gì đã xảy ra?
Tính năng mới đã thêm hai bảng lớn.
Chúng ta làm chúng nhỏ lại được không?
Được, chúng ta chỉ cần lấy một trong mỗi bốn giá trị.
Như vậy tiết kiệm được bao nhiêu?
Khoảng sáu kilobyte, hiện tại như vậy là đủ.
Còn sau này thì sao?
Khi đó chúng ta nên nghĩ đến một con chip lớn hơn.
Làm sao để một chương trình nhỏ hơn hoặc nhanh hơn?
đo trước
cái gì chiếm nhiều nhất
bạn đã thay đổi gì
Tôi luôn đo trước, vì tôi hay đoán sai. Thường thì một phần nhỏ chiếm gần hết thời gian. Năm ngoái tôi tìm ra một vòng lặp sao chép cùng một dữ liệu ba lần. Tôi bỏ hai lần sao chép, và chương trình nhanh hơn nhiều.

Tôi đã tạo một nhánh mới cho tính năng này.
Có xung đột trong hai tệp này.
Hãy kéo các thay đổi mới nhất về trước khi bạn bắt đầu.
Tôi thích giữ các commit nhỏ hơn.
Thay đổi này đã làm hỏng bản build tối qua.
Chúng ta có thể quay lại phiên bản trước đó.
Tôi không đẩy được thay đổi của mình lên. Sai ở đâu vậy?
Sáng nay tôi đã sửa cùng tệp đó.
Ồ, vậy là có xung đột. Phiên bản nào đúng?
Chúng ta cần cả hai, chúng sửa những chỗ khác nhau.
Bạn giúp tôi gộp chúng lại được không?
Được chứ, chúng ta cùng xem qua từng chỗ.
Lần sau làm sao để tránh chuyện này?
Chúng ta có thể chia tệp đó ra, đằng nào nó cũng quá dài.
Đội của bạn cùng làm việc trên một bộ code thế nào?
các nhánh
các lần review
bạn làm gì khi có xung đột
Mỗi người làm việc trên một nhánh riêng. Khi một thay đổi đã sẵn sàng, một người khác đọc nó và đặt câu hỏi. Rồi chúng tôi gộp nó vào nhánh chính. Xung đột ít khi xảy ra, vì chúng tôi gộp thường xuyên và giữ các thay đổi nhỏ.

Chúng tôi dự định phát hành vào thứ Năm.
Mọi bước kiểm tra phải xong trước buổi trưa.
Tôi đang viết ghi chú phát hành.
Vẫn còn hai vấn đề đã biết chưa giải quyết.
Hãy chắc chắn rằng bạn dùng đúng phiên bản.
Tuần này chúng ta không nên thêm gì mới.
Chúng ta sẵn sàng phát hành chưa?
Gần xong, chúng tôi đang chờ một bài test cuối.
Nếu nó bị lỗi thì sao?
Khi đó chúng ta sẽ phát hành mà không có chức năng đó.
Khách hàng có biết về các vấn đề còn lại không?
Có, chúng được ghi trong ghi chú phát hành.
Tốt. Ai gửi các tệp?
Tôi sẽ gửi ngay khi bạn đồng ý.
Bạn kiểm tra những gì trước khi hoàn thành một công việc?
kết quả
các tài liệu
ai cần được biết
Trước khi hoàn thành một công việc, tôi chạy lại tất cả các bài test một lần nữa. Tôi đọc các thay đổi của mình như thể người khác viết chúng. Rồi tôi cập nhật tài liệu và đóng ticket. Cuối cùng tôi báo cho những người đang chờ nó.

Tôi muốn xin nghỉ thứ Sáu.
Tôi sẽ vắng mặt một tuần vào tháng Ba.
Trong các việc của tôi, việc nào gấp nhất?
Đồng nghiệp của tôi sẽ theo dõi email giúp tôi.
Tôi có thể xem tin nhắn vào buổi tối.
Tôi thấy không khỏe, nên tôi sẽ ở nhà.
Bạn muốn nói chuyện với tôi à?
Vâng, tôi muốn xin nghỉ năm ngày.
Bạn định nghỉ khi nào?
Tuần cuối của tháng Ba, nếu được ạ.
Lúc đó gần ngày phát hành. Ai có thể làm thay bạn?
Tôi đã nhờ một đồng nghiệp, và cô ấy làm được.
Vậy tôi đồng ý. Chúc bạn nghỉ vui vẻ.
Cảm ơn, tôi sẽ bàn giao mọi thứ trước khi nghỉ.
Bạn sẽ làm gì nếu được nghỉ một tuần?
bạn sẽ đi đâu
bạn sẽ đi cùng ai
bạn sẽ ăn gì
Tôi sẽ đi biển với gia đình. Chúng tôi sẽ dậy muộn, bơi vào buổi sáng và ăn cá tươi vào buổi tối. Tôi sẽ để máy tính xách tay ở nhà. Sau vài ngày không có email, tôi luôn ngủ ngon hơn nhiều.

Vui lòng tắt nguồn trước khi bạn chạm vào bất cứ thứ gì.
Những dây cáp này dùng cho các bo mạch mới.
Hãy để dụng cụ lại đúng chỗ của chúng.
Bộ nguồn được đặt ở mười hai vôn.
Ở trong này luôn phải đeo kính bảo hộ.
Ai đó đã dùng bo mạch này làm đồ dự phòng.
Chào mừng bạn đến phòng thí nghiệm. Đây là lần đầu bạn đến à?
Vâng, vậy nhờ bạn cho tôi biết các quy định.
Điều quan trọng nhất là tắt nguồn trước khi thay dây cáp.
Tôi hiểu rồi, còn công tắc chính ở đâu?
Nó là cái màu đỏ cạnh cửa.
Cảm ơn, và tôi dùng máy hiện sóng này được không?
Được, nhưng hãy ghi tên bạn vào danh sách.
Tất nhiên, tôi sẽ làm ngay.
Hãy mô tả nơi bạn làm việc.
căn phòng
những thứ trên bàn của bạn
bạn muốn thay đổi gì
Tôi làm việc trong một phòng lớn với tám người khác. Trên bàn tôi có hai màn hình, một bo mạch nhỏ và quá nhiều dây cáp. Phòng thí nghiệm ở ngay bên cạnh, nên tôi có thể test rất nhanh. Tôi muốn có thêm cây xanh và bớt ồn một chút.

Tôi muốn giúp, nhưng tuần này tôi bận.
Mỗi bên nhường một chút được không?
Tôi cần làm xong phần này trước.
Có thật sự cần trước thứ Sáu không?
Tôi không phải là người phù hợp nhất cho việc này.
Để tôi xem ai đang rảnh.
Này, hôm nay bạn sửa cái này giúp tôi được không?
Tôi xin lỗi, hôm nay tôi thật sự không làm được.
Chỉ là một việc nhỏ thôi.
Tôi tin bạn, nhưng tôi có hạn chót lúc ba giờ.
Được rồi. Thế ngày mai thì sao?
Sáng mai thì được, nếu bạn gửi cho tôi thông tin chi tiết.
Tuyệt, tôi sẽ gửi ngay.
Cảm ơn bạn đã thông cảm, hẹn gặp ngày mai.
Bạn có thấy dễ khi nói "không" ở chỗ làm không? Tại sao?
bạn cảm thấy thế nào
bạn nói gì
sau đó chuyện gì xảy ra
Với tôi điều đó không dễ, vì tôi thích giúp đỡ. Nhưng khi việc gì cũng nhận lời, tôi chẳng làm xong việc gì. Vì vậy tôi giải thích mình đang làm gì và đề nghị một lúc khác. Hầu hết mọi người đều vui vẻ với điều đó, vì họ biết phải chờ đợi gì.

Tôi có vài góp ý cho bạn, nếu bạn có một phút.
Bạn đã điều hành cuộc họp đó rất tốt.
Tôi thấy khó hiểu ở phần cuối.
Lần sau, hãy hỏi tôi trước khi bạn đổi kế hoạch.
Tôi có thể làm tốt hơn ở điểm nào?
Cảm ơn, điều đó rất hữu ích với tôi.
Thế nào, bài thuyết trình của tôi ra sao?
Nó rõ ràng, và các ví dụ rất hay.
Còn điều gì có thể tốt hơn?
Bạn nói quá nhanh ở phần cuối.
Tôi biết, lúc đó tôi sắp hết giờ.
Có lẽ bạn có thể bỏ bớt một phần.
Ý hay. Phần nào?
Tôi sẽ bỏ slide về lịch sử.
Bạn thích nhận góp ý như thế nào?
khi nào và ở đâu
điều gì giúp bạn
điều gì không có ích
Tôi thích nhận góp ý sớm, khi tôi còn nhớ mình đã làm gì. Nó nên riêng tư và cụ thể. Một ví dụ giúp tôi nhiều hơn một nhận xét chung chung. Khi góp ý khó nghe, tôi chờ một ngày rồi mới trả lời.

Chuyến bay của tôi khởi hành sớm vào thứ Ba.
Tôi muốn đặt một phòng cho ba đêm.
Đi đến sân bay mất bao lâu?
Cho tôi xin biên lai được không?
Tôi đến đây để gặp một khách hàng.
Tàu đang bị trễ một tiếng.
Chào buổi tối. Anh chị có đặt phòng trước không?
Có, hai đêm, từ hôm nay đến thứ Năm.
Cho tôi xem hộ chiếu được không?
Tất nhiên, đây ạ.
Bữa sáng từ bảy giờ đến mười giờ. Anh chị có cần gì nữa không?
Có, bạn gọi giúp tôi một chiếc taxi lúc tám giờ ngày mai được không?
Không vấn đề gì. Anh chị đi đâu?
Đến chỗ một khách hàng, cách đây khoảng hai mươi phút.
Hãy kể về một chuyến đi mà bạn nhớ rõ.
bạn đã đi đâu
bạn đã làm gì ở đó
điều gì làm bạn ngạc nhiên
Hai năm trước tôi đến một thành phố khác để dự một khóa đào tạo. Khóa học thì tốt, nhưng tôi nhớ nhất là các buổi tối. Chúng tôi đi bộ dọc bờ sông và thử món ăn địa phương. Tôi ngạc nhiên vì đường phố ban đêm yên tĩnh đến vậy.

Bạn có muốn đi ăn trưa cùng chúng tôi không?
Tôi sẽ dùng món gà với cơm.
Món này có cay lắm không?
Cho chúng tôi xin hóa đơn được không?
Hôm nay tôi mời bữa trưa.
Tôi no rồi, nhưng món ăn rất ngon.
Có nhiều món quá. Bạn gợi ý món nào?
Hãy thử món phở, ở đây món đó nổi tiếng.
Nó có cay không?
Không hẳn, ớt được để riêng bên cạnh.
Tuyệt. Còn bạn ăn gì?
Cá nướng với cơm và rau tươi.
Trông ngon quá. Món này ăn thế nào?
Cho rau thơm vào trước, rồi vắt thêm chút chanh.
Món nào của nước bạn mà du khách nào cũng nên thử?
món đó có những gì
bạn ăn nó thế nào
tìm món ngon nhất ở đâu
Du khách nào cũng nên thử món phở của chúng tôi. Nó có bánh phở, thịt bò và rất nhiều rau thơm tươi. Mọi người thường ăn phở vào bữa sáng ở các quán nhỏ ven đường. Quán ngon nhất mà tôi biết ở gần trường cũ của tôi, và nước dùng ở đó được ninh suốt đêm.

Năm nay tôi đã hoàn thành hai dự án lớn.
Tôi đã cải thiện cách chúng ta test các driver.
Tôi đã giúp hai đồng nghiệp mới bắt đầu công việc.
Tôi muốn nhận thêm trách nhiệm.
Đến nay tôi đã làm ở đây ba năm.
Tôi hy vọng chúng ta cũng có thể nói về lương của tôi.
Bạn cảm thấy thế nào về năm nay?
Tôi hài lòng, vì tôi đã học được rất nhiều.
Bạn tự hào nhất về điều gì?
Tôi đã tự động hóa các bài test, và việc đó tiết kiệm cho chúng ta nhiều tuần.
Tôi đồng ý, việc đó đã giúp mọi người. Tiếp theo bạn muốn gì?
Tôi muốn dẫn dắt một dự án nhỏ.
Điều đó có thể được. Bạn cần gì từ tôi?
Tôi cần được đào tạo thêm và lời khuyên của anh chị.
Năm nay bạn đã đạt được những gì?
một kết quả
nó đã giúp ích thế nào
tiếp theo là gì
Năm nay tôi đã học cách viết driver cho một con chip mới. Tôi cũng tự động hóa một bài test mà trước đây chúng tôi làm bằng tay. Nó tiết kiệm cho đội khoảng hai tiếng mỗi tuần. Năm tới tôi muốn tự mình dẫn dắt một dự án nhỏ.

Chỗ bạn đang là mấy giờ?
Chúng tôi đi trước bạn bảy tiếng.
Chúng ta dời cuộc họp sang buổi chiều được không?
Tôi sẽ ghi lại cuộc họp cho bạn.
Văn phòng của chúng tôi đóng cửa vào thứ Hai.
Vui lòng trả lời khi ngày làm việc của bạn bắt đầu.
Chúng ta họp lúc bốn giờ chiều được không?
Lúc đó bên tôi là mười một giờ đêm.
Ồ, xin lỗi! Giờ nào tiện hơn cho bạn?
Mười giờ sáng theo giờ của bạn thì tuyệt vời.
Giờ đó được. Chúng ta cần bao lâu?
Nửa tiếng chắc là đủ.
Bạn gửi lời mời họp nhé?
Vâng, và tôi sẽ thêm một chương trình họp ngắn.
Làm việc với những người ở xa có gì khó?
thời gian
ngôn ngữ
cách giải quyết
Vấn đề lớn nhất là thời gian, vì mỗi ngày chúng tôi chỉ có chung hai tiếng. Một câu hỏi đơn giản có thể mất cả ngày. Vì vậy tôi viết tin nhắn đầy đủ và giải thích bối cảnh. Thỉnh thoảng tôi cũng thích thấy mặt nhau, nên mỗi tuần một lần chúng tôi bật camera.

Chúc mừng, bạn đã làm rất xuất sắc!
Không có bạn thì chúng tôi đã không làm được.
Khách hàng rất hài lòng với sản phẩm.
Tôi tự hào được là một phần của đội này.
Việc đó khó, nhưng rất đáng công.
Chúng ta hãy nghỉ một chút trước dự án tiếp theo.
Chúng ta làm được rồi! Sản phẩm đã chạy trên đường.
Tôi khó mà tin được, chúc mừng tất cả mọi người.
Driver của bạn chưa hỏng lần nào.
Cảm ơn, nhưng cả đội đã cùng test nó.
Khoảnh khắc đẹp nhất với bạn là gì?
Khi động cơ quay lần đầu tiên.
Vậy tiếp theo bạn sẽ làm gì?
Trước hết là một kỳ nghỉ, rồi làm một thứ hoàn toàn mới.
Hãy kể về một thành công mà bạn chia sẻ cùng người khác.
mục tiêu
phần đóng góp của bạn
các bạn đã ăn mừng thế nào
Mùa xuân vừa rồi, đội chúng tôi hoàn thành một bo mạch cho một khách hàng mới. Mọi người đều làm việc chăm chỉ, và phần của tôi là driver truyền thông. Vào ngày cuối, tất cả bài test đều qua, chúng tôi vỗ tay và chụp một tấm ảnh. Buổi tối chúng tôi cùng nhau đi ăn.

Tôi hiểu cái hay của cách làm đó, nhưng nó có cái giá của nó.
Nếu đi theo hướng đó, chúng ta sẽ phải viết lại một nửa số bài test.
Điều làm tôi lo là việc debug sẽ khó đến mức nào.
Ở đây phải đánh đổi giữa thiết kế đơn giản hơn và phản hồi nhanh hơn.
Tôi nghiêng về lựa chọn thứ hai, trừ khi có ai phản đối mạnh.
Khoan hãy quyết định cho đến khi chúng ta đo cả hai.
Tôi sẽ đặt mọi thứ vào một task. Như vậy đơn giản hơn, đúng không?
Lúc đầu thì đơn giản hơn, nhưng một hàm chậm sẽ chặn tất cả các hàm khác.
Thực tế thì khả năng xảy ra là bao nhiêu?
Tháng trước nó đã xảy ra hai lần, nên tôi không cho là khó xảy ra.
Cũng hợp lý. Nhưng hai task thì tốn thêm bộ nhớ.
Đúng vậy, nhưng chúng ta chỉ cần khoảng hai kilobyte cho ngăn xếp thứ hai.
Được rồi, cần gì để thuyết phục những người còn lại?
Cho tôi hai ngày, tôi sẽ cho bạn xem cả hai phiên bản với số liệu thật.
Hãy mô tả một quyết định kỹ thuật mà cả hai bên đều có lý lẽ tốt.
hai lựa chọn
lý lẽ mạnh nhất của mỗi bên
quyết định được đưa ra thế nào
Có lần chúng tôi phải chọn giữa việc tự viết bộ lập lịch và dùng một bộ có sẵn. Tự viết trông rất hấp dẫn, vì chúng tôi sẽ có toàn quyền kiểm soát. Mặt khác, không ai nói được năm năm nữa ai sẽ chăm lo cho nó. Cuối cùng chúng tôi dùng bộ có sẵn và dành thời gian tiết kiệm được để test tốt hơn. Nhìn lại, tôi mừng vì đã làm vậy, dù lúc đó tôi đã phản đối.

Chúng ta giữ được ngày giao nếu chịu bỏ bớt một tính năng.
Đòi hỏi như vậy là nhiều trong một thời gian ngắn thế này.
Hay là chúng tôi giao phần cơ bản trước, phần còn lại hai tuần sau?
Tôi thà hứa ít hơn mà giao đúng hạn.
Mỗi yêu cầu thêm vào đều gây rủi ro cho việc test.
Miễn là giao diện giữ nguyên, chúng tôi có thể bắt đầu ngay.
Bên bán hàng đã hứa với khách thêm ba chức năng trước tháng Sáu.
Tôi hiểu áp lực đó, nhưng không ai hỏi chúng tôi trước khi hứa như vậy.
Đội của bạn làm thêm giờ một chút trong vài tuần được không?
Cách đó giúp được một thời gian ngắn, nhưng người mệt mỏi sẽ gây ra những lỗi đắt giá.
Vậy tôi nói gì với khách hàng?
Hãy nói là họ sẽ có hai chức năng quan trọng nhất vào tháng Sáu và cái thứ ba vào tháng Tám.
Họ sẽ không vui vẻ gì đâu.
Có lẽ không, nhưng họ sẽ còn ít vui hơn nhiều với một sản phẩm bị lỗi.
Hãy kể về một lần bạn phải thương lượng điều gì đó.
mỗi bên muốn gì
bạn đã nhượng bộ điều gì
bạn đã học được gì
Năm ngoái một khách hàng muốn có chức năng mới bốn tuần trước khi phát hành. Phản ứng đầu tiên của tôi là từ chối, nhưng tôi hỏi vì sao họ cần gấp như vậy. Hóa ra họ chỉ cần một phần nhỏ của nó cho một buổi trình diễn. Chúng tôi làm phần đó trong ba ngày và chuyển phần còn lại sang phiên bản sau. Tôi học được rằng yêu cầu đầu tiên hiếm khi là nhu cầu thật sự.

Tôi hiểu vì sao anh chị bực bội, ở vị trí của anh chị tôi cũng thấy vậy.
Để tôi chắc rằng mình đã hiểu điều gì quan trọng nhất với anh chị.
Tôi không muốn hứa gì trước khi xem xét các dữ kiện.
Điều tôi làm được là báo tình hình cho anh chị mỗi sáng cho đến khi nó chạy.
Đáng lẽ chúng tôi phải báo sớm hơn, và tôi xin lỗi về điều đó.
Tôi muốn cuộc nói chuyện này tập trung vào cách khắc phục vấn đề.
Đây là lần thứ ba rồi! Tôi bắt đầu mất kiên nhẫn.
Anh chị hoàn toàn có quyền bực mình, và tôi sẽ không viện cớ.
Lần trước bạn nói với tôi là nó đã được sửa dứt điểm.
Chúng tôi đã sửa một nguyên nhân, nhưng có vẻ còn nguyên nhân thứ hai đằng sau.
Vậy làm sao tôi biết lần này sẽ khác?
Lần này chúng tôi tái hiện được lỗi, và chính anh chị sẽ nhận được kết quả test.
Được, nhưng tôi muốn nói chuyện với người phụ trách.
Tất nhiên, tôi sẽ nhờ quản lý của tôi gọi lại cho anh chị trước cuối ngày.
Bạn sẽ làm gì nếu một khách hàng quát bạn qua điện thoại?
bạn sẽ giữ bình tĩnh thế nào
bạn sẽ nói gì trước
bạn sẽ làm gì sau cuộc gọi
Trước hết, tôi sẽ tự nhắc mình rằng người đó giận vì vấn đề, không phải giận tôi. Tôi sẽ để họ nói hết mà không ngắt lời, dù có vài điều không công bằng. Rồi tôi sẽ nhắc lại ý chính bằng lời của mình, cách này thường làm mọi thứ dịu lại. Tôi sẽ không bàn xem lỗi của ai, vì điều đó chẳng bao giờ có ích. Sau cuộc gọi, tôi sẽ ghi lại những gì mình đã hứa và báo cho đội.

Hóa ra vấn đề đã có ở đó từ nhiều tháng trước.
Lúc đầu chúng tôi nghĩ đó là lỗi phần cứng, nhưng chúng tôi đã sai.
Hai task tranh nhau cùng một tài nguyên.
Không ai để ý, vì nó chỉ lộ ra khi tải nặng.
Thứ chúng tôi thấy chỉ là triệu chứng, không phải nguyên nhân thật sự.
Để nó không xảy ra nữa, chúng tôi đã thêm một bước kiểm tra vào mỗi bản build.
Hãy giải thích cho tôi từng bước. Thực ra cái gì đã trục trặc?
Một bộ đếm thời gian hết hạn sớm hơn dự kiến, nên bộ điều khiển bỏ mất dữ liệu hợp lệ.
Tại sao các bài test của chúng ta không phát hiện ra?
Chúng chỉ từng chạy ở nhiệt độ phòng, nơi bộ đếm hoạt động hoàn toàn tốt.
Bạn chắc chắn đến mức nào rằng đây là nguyên nhân thật?
Rất chắc chắn, vì giờ chúng tôi bật tắt được lỗi này.
Chúng ta sẽ thay đổi điều gì?
Từ giờ, mọi thứ có giới hạn thời gian đều sẽ được test cả trong môi trường lạnh.
Hãy giải thích một vấn đề mà nguyên nhân tưởng như rõ ràng hóa ra lại sai.
mọi người đã nghĩ gì
điều gì làm bạn nghi ngờ
nguyên nhân thật
Một thiết bị ở chỗ khách hàng cứ khởi động lại mỗi đêm vào khoảng cùng một giờ. Ai cũng nghĩ là do phần mềm của chúng tôi, vì chúng tôi vừa phát hành bản cập nhật. Điều làm tôi nghi ngờ là trong bốn mươi thiết bị chỉ có một cái bị. Tôi xin một tấm ảnh chụp nơi đó, và nó nằm ngay cạnh một hệ thống làm mát lớn. Mỗi lần hệ thống đó bật lên, điện áp nguồn tụt xuống trong giây lát. Một bộ lọc nhỏ đã giải quyết được, còn phần mềm của chúng tôi vẫn ổn từ đầu.

Thay vì đưa bạn câu trả lời, để tôi hỏi bạn một câu.
Hãy thử giải thích cho tôi như thể tôi không biết gì về nó.
Đừng lo về việc phải làm đúng ngay lần đầu.
Bất cứ khi nào bị kẹt hơn một tiếng, hãy đến tìm tôi.
Ý tưởng thì không có gì sai, nhưng cách đặt tên làm nó khó hiểu.
Càng đọc nhiều code của người khác, bạn sẽ càng nhanh.
Tôi làm cái này cả ngày rồi mà chẳng đi đến đâu.
Ai trong chúng ta cũng từng như vậy. Đến giờ bạn đã loại trừ được những gì?
Dây nối thì ổn, và các cài đặt khớp với tài liệu hướng dẫn.
Tốt, vậy điều đơn giản nhất vẫn có thể sai là gì?
Có khi nào clock còn chưa chạy không?
Đó chính là thứ tôi sẽ kiểm tra tiếp theo, và chỉ mất một phút.
Bạn nói đúng! Đáng lẽ tôi phải nghĩ ra điều đó.
Bạn đã nghĩ ra đấy chứ, tôi chỉ đặt câu hỏi thôi.
Điều gì làm nên một người hướng dẫn giỏi?
họ đối xử với sai lầm thế nào
giúp đến mức nào là đủ
một người mà bạn đã học hỏi
Một người hướng dẫn giỏi không giải quyết vấn đề thay bạn, dù làm vậy thường nhanh hơn. Trưởng nhóm đầu tiên của tôi hay hỏi tôi đã thử những gì, và khi trả lời xong, tôi thường đã biết phải làm gì tiếp. Anh ấy cũng nói cởi mở về sai lầm của chính mình, nhờ vậy tôi dễ thừa nhận sai lầm của tôi hơn. Giờ tôi cố làm giống như vậy. Phần khó là giữ im lặng khi tôi đã nhìn ra câu trả lời.

Chúng ta bắt đầu nhé, hay vẫn còn đợi ai?
Mục tiêu hôm nay là thống nhất một giải pháp, không phải bàn từng chi tiết.
Điều đó đáng bàn, nhưng chúng ta hãy trao đổi riêng sau.
Chúng ta chưa nghe ý kiến của tất cả, vậy bạn nghĩ sao?
Tôi để ý là sắp hết giờ, nên chúng ta chuyển sang điểm cuối nhé.
Trước khi kết thúc, để tôi tóm lại ai làm việc gì.
Điều đó làm tôi nhớ ra, chúng ta cũng nên nói về cái màn hình cũ.
Ý hay, nhưng ta tạm gác lại cho đến khi xong việc này được không?
Được. Tôi chỉ nghĩ là cả kế hoạch này không thực tế.
Phần nào làm bạn lo nhất, ngày giao hay khối lượng công việc?
Thật lòng thì là ngày giao. Hai tuần là không đủ.
Vậy hãy xem chúng ta có thể chuyển gì sang bản phát hành sau.
Như vậy sẽ khác đi rất nhiều.
Tuyệt, vậy là thống nhất, chiều nay tôi sẽ gửi kế hoạch mới cho mọi người.
Tại sao nhiều cuộc họp lại lãng phí thời gian đến vậy, và bạn sẽ thay đổi điều gì?
điều gì thường trục trặc
một quy tắc bạn muốn đưa ra
khi nào thì không cần họp
Theo kinh nghiệm của tôi, hầu hết các cuộc họp tệ đều không có mục tiêu rõ ràng, nên mọi người nghĩ gì nói nấy. Nếu được đưa ra một quy tắc, tôi sẽ yêu cầu mỗi lời mời phải có một câu hỏi mà chúng ta muốn trả lời. Tôi cũng sẽ mời ít người hơn và chia sẻ thông tin trước. Và nếu chỉ có hai người nói, thì có lẽ ngay từ đầu đó đã không nên là một cuộc họp.

Tôi sẽ nói ngắn gọn và bắt đầu với con số quan trọng nhất.
Nói ngắn gọn, chúng tôi đang đúng tiến độ, nhưng cần anh chị quyết định một việc.
Mỗi tuần chậm trễ khiến chúng ta tốn gần bằng thuê thêm một kỹ sư.
Có hai hướng đi tiếp, và tôi đề xuất hướng đầu tiên.
Tôi sẽ không nói các chi tiết kỹ thuật, trừ khi anh chị muốn nghe.
Nếu hôm nay anh chị chỉ nhớ một điều, hãy nhớ biểu đồ này.
Bạn có năm phút. Bạn cần gì từ chúng tôi?
Cần anh chị duyệt một hệ thống test có thể hoàn vốn trong vòng một năm.
Khẳng định như vậy là mạnh đấy. Bạn tính ra điều đó thế nào?
Chúng ta tốn ba mươi giờ mỗi tuần để test thủ công, hệ thống này sẽ giảm xuống còn năm.
Chuyện gì xảy ra nếu chúng ta không đầu tư?
Hiện tại thì vẫn xoay xở được, nhưng mỗi sản phẩm mới sẽ làm tình hình tệ hơn.
Gửi tôi các số liệu, và tôi sẽ cân nhắc.
Chúng đã ở trong hộp thư của anh chị, kèm một bản tóm tắt một trang.
Hãy thuyết phục quản lý đầu tư vào một thứ mà đội bạn cần.
hiện nay nó làm bạn tốn kém gì
nó sẽ thay đổi điều gì
bạn đang đề nghị điều gì
Hiện tại bốn người chúng tôi dùng chung một bàn test, nên lúc nào cũng có người phải chờ. Chúng tôi đã ghi lại trong một tháng, và tổng cộng mất gần hai ngày làm việc mỗi tuần. Một bàn thứ hai tốn khoảng bằng một tháng chậm trễ như vậy. Nó cũng giúp chúng tôi test song song và phát hiện vấn đề sớm hơn. Tôi xin một quyết định trước thứ Sáu, vì giao hàng mất sáu tuần.

Con số đó làm tôi ngạc nhiên, bạn giải thích từng bước cho tôi được không?
Ước lượng này dựa trên những giả định nào?
Nghe có vẻ lạc quan, nếu xét lần trước đã mất bao lâu.
Tôi sẽ yên tâm hơn với một khoảng thời gian thay vì một ngày duy nhất.
Nó có tính cả thời gian mà ta luôn phải mất để sửa những lỗi tìm ra không?
Hãy xem lại các con số ngay khi chúng ta biết rõ hơn.
Tôi đoán là tôi xong driver mới trong ba ngày.
Ấn tượng đấy, nhưng đã tính cả phần test và review chưa?
Chưa tính review. Vậy cứ cho là bốn ngày đi.
Còn những điều chúng ta chưa biết thì sao, chẳng hạn như công cụ mới?
Câu hỏi hay. Tôi chưa dùng nó bao giờ.
Vậy tôi sẽ tính một tuần, và nếu bạn làm nhanh hơn thì cả hai đều vui.
Như vậy có hơi bi quan không?
Có thể, nhưng tôi chưa bao giờ hối tiếc vì có thêm một ngày.
Tại sao các dự án gần như luôn mất nhiều thời gian hơn kế hoạch?
mọi người quên gì
vì sao không ai nói ra
điều gì giúp được
Tôi nghĩ lý do chính là chúng ta lập kế hoạch cho một ngày mọi thứ đều suôn sẻ, và ngày đó không bao giờ đến. Có người bị ốm, một linh kiện về trễ, hoặc yêu cầu thay đổi. Mọi người thường biết kế hoạch quá gấp, nhưng không ai muốn là người nói ra. Điều có ích là xem những việc tương tự thực ra đã mất bao lâu. Nó không thú vị bằng một lời đoán táo bạo, nhưng thường gần sự thật hơn nhiều.

Tôi cảm thấy chúng ta khởi đầu không suôn sẻ, và tôi muốn thay đổi điều đó.
Tôi không có ý chỉ trích bạn, tôi chỉ muốn hiểu thôi.
Khi bạn nói điều đó trong cuộc họp, tôi thật sự thấy khó chịu.
Có thể tôi đã hiểu sai tin nhắn của bạn, nên hãy cho tôi biết ý bạn là gì.
Cả hai chúng ta muốn cùng một điều, chỉ là nhìn ra những cách khác nhau để đạt được nó.
Tôi có thể làm gì để mọi chuyện dễ dàng hơn cho bạn không?
Bạn đã sửa code của tôi mà không thèm hỏi tôi.
Bạn nói đúng, đáng lẽ tôi phải nói với bạn trước, và tôi xin lỗi.
Nó làm tôi trông như không làm được việc của mình.
Đó là điều tôi không hề muốn, vì tôi thật sự tôn trọng công việc của bạn.
Vậy sao bạn không gọi cho tôi?
Lúc đó tôi đang vội, và tôi không nghĩ bạn sẽ cảm thấy thế nào.
Được rồi. Lần sau mình thống nhất là nói chuyện trước nhé.
Đồng ý, và nếu có gì làm bạn khó chịu nữa thì hãy nói ngay với tôi.
Bạn sẽ xử lý thế nào nếu trong đội có hai người không hợp nhau?
bạn có can thiệp hay không
bạn sẽ nói chuyện với họ thế nào
bạn sẽ tránh điều gì
Nếu chỉ ảnh hưởng đến hai người họ, tôi sẽ cho họ một ít thời gian để tự giải quyết. Ngay khi cả đội bắt đầu chịu ảnh hưởng, tôi sẽ nói chuyện riêng với từng người. Tôi sẽ hỏi họ cần gì thay vì hỏi ai gây ra trước. Sau đó tôi sẽ cho họ gặp nhau và để họ thống nhất một hai quy tắc đơn giản. Điều tôi sẽ tránh là nói về chuyện đó trước mặt mọi người, vì nó chỉ làm người ta phòng thủ hơn.

Khả năng xảy ra thì nhỏ, nhưng thiệt hại sẽ rất lớn.
Kế hoạch của chúng ta là gì nếu nhà cung cấp làm ta thất vọng?
Chúng ta không thể loại trừ điều đó, nên tốt hơn là chuẩn bị trước.
Tôi thà nói chuyện đó bây giờ còn hơn là giữa lúc khủng hoảng.
Đó là rủi ro đã được tính toán, và tôi nghĩ đáng để chấp nhận.
Nếu tình huống xấu nhất xảy ra, chúng ta vẫn quay lại được phiên bản cũ.
Hãy nói thật với tôi. Điều gì làm bạn mất ngủ?
Chúng ta phụ thuộc vào một nhà cung cấp duy nhất, và họ đã trễ hai lần rồi.
Có phương án thay thế nào không?
Có, nhưng để bo mạch của ta dùng được con chip đó sẽ mất sáu tuần.
Chúng ta chuẩn bị song song việc đó để phòng hờ được không?
Được, nếu chúng ta dành ra được một người trong khoảng một tháng.
Cứ làm vậy đi. Tôi có cần biết thêm gì nữa không?
Chỉ là tôi muốn mỗi tháng cùng anh chị xem lại danh sách này.
Rủi ro lớn nhất trong công việc hiện tại của bạn là gì, và bạn xử lý nó thế nào?
điều gì có thể xảy ra
khả năng xảy ra bao nhiêu
bạn đã chuẩn bị gì
Rủi ro lớn nhất trong dự án của chúng tôi là chỉ có một người thật sự hiểu phần cũ nhất của phần mềm. Anh ấy định nghỉ hưu, và hầu như chẳng có gì được ghi lại. Khó có chuyện anh ấy nghỉ ngay ngày mai, nhưng nếu có thì chúng tôi sẽ rất khốn đốn. Vì vậy chúng tôi bắt đầu làm việc theo cặp, và mỗi tuần lại có một người khác sửa lỗi ở phần đó. Hiện tại thì chậm hơn, nhưng tôi ngủ ngon hơn.

Hãy giữ bình tĩnh và xác định xem chúng ta thật sự biết những gì.
Ngay lúc này, khôi phục dịch vụ quan trọng hơn là tìm lý do.
Còn ai cần được báo, và ai sẽ báo cho họ?
Tôi sẽ lo phần khách hàng trong khi bạn xem log.
Sau này chúng ta sẽ tìm giải pháp đàng hoàng, nhưng tối nay thế này là tạm được.
Hãy ghi lại mọi thứ chúng ta thử, nếu không sẽ cứ đi vòng vòng.
Cả dây chuyền đã dừng, và tôi đang mất tiền từng phút!
Tôi đã kết nối rồi, anh chị hãy nói chính xác thấy gì trên màn hình.
Nó báo là bộ điều khiển không phản hồi.
Được rồi, từ hôm qua có gì bị thay đổi không, dù nhỏ đến đâu?
À, tối qua có người cài một bản cập nhật.
Vậy trước hết hãy quay lại phiên bản trước, rồi hỏi nguyên nhân sau.
Nó chạy lại rồi! Thật nhẹ cả người.
Tốt, cứ để nguyên như vậy, và ngày mai tôi sẽ gọi để nói chi tiết.
Hãy kể về một ngày căng thẳng ở chỗ làm và bạn đã vượt qua thế nào.
nó bắt đầu thế nào
ai đã làm gì
bạn sẽ làm gì khác đi
Nó bắt đầu bằng một cuộc gọi lúc bảy giờ sáng, vì một hệ thống test ở nhà máy của khách hàng đã dừng. Trong giờ đầu tiên mỗi người thử một kiểu, và chúng tôi chỉ làm mọi thứ rối hơn. Rồi một người trong chúng tôi đứng ra dẫn dắt và giao cho mỗi người đúng một việc. Sau đó mọi chuyện nhanh đến bất ngờ, và đến giờ ăn trưa thì hệ thống chạy lại. Lần sau tôi sẽ dành năm phút đầu tiên để quyết định ai làm việc gì.

Điểm mạnh tôi muốn nói đến đầu tiên là tôi làm gì cũng làm đến cùng.
Tôi tự thấy mình là người hỏi sớm thay vì để muộn.
Điều thu hút tôi ở vị trí này là sự kết hợp giữa phần cứng và phần mềm.
Nhìn lại, đáng lẽ tôi nên nhờ giúp đỡ sớm hơn nhiều.
Tôi đang tìm một nơi mà tôi có thể phát triển và vẫn được viết code.
Dựa trên kinh nghiệm của mình, tôi mong mức lương ở phần trên của khoảng đó.
Tại sao chúng tôi nên chọn bạn thay vì một người có nhiều kinh nghiệm hơn?
Vì tôi đã học ba hệ thống mới trong hai năm, và hệ thống của công ty sẽ không làm tôi sợ.
Hãy kể về một lần bạn bất đồng với sếp.
Anh ấy muốn bỏ qua các bài test chịu tải, nên tôi cho anh ấy xem lần trước chúng đã tìm ra gì.
Và nếu anh ấy vẫn từ chối thì sao?
Tôi sẽ chấp nhận, nhưng sẽ ghi lại những lo ngại của mình bằng văn bản.
Bạn thấy mình ở đâu trong năm năm nữa?
Lý tưởng nhất, tôi sẽ là người mà mọi người tìm đến khi một driver trục trặc.
Tại sao bạn muốn đổi việc, và bạn đang tìm kiếm điều gì?
bạn thích gì ở công việc hiện tại
điều gì còn thiếu
bạn sẽ mang theo điều gì
Tôi vẫn thích công việc hiện tại, và tôi có những đồng nghiệp tốt ở đó. Điều còn thiếu là sự đa dạng, vì bốn năm nay tôi chỉ làm một sản phẩm. Tôi đang tìm một vị trí mà tôi có thể theo một dự án từ bản phác thảo đầu tiên đến thiết bị hoàn chỉnh. Tôi sẽ mang theo kinh nghiệm vững chắc về driver và sự kiên nhẫn để lần ra những lỗi kỳ lạ. Tôi cũng muốn làm việc trong một đội quốc tế, vì vậy ngày nào tôi cũng luyện tiếng Anh.

Bạn sẽ không tin chuyện gì xảy ra với tôi trên đường đi làm đâu.
Tôi vừa gập máy tính lại thì điện thoại bắt đầu reo.
Chúng tôi đã chờ suốt một tiếng rồi mới có người để ý.
Nói ngắn gọn là chúng tôi đã lỡ chuyến bay.
Lúc đó nó như một thảm họa, nhưng từ đó đến giờ chúng tôi vẫn cười về chuyện đó.
Bài học của câu chuyện là lúc nào cũng nên dán nhãn cho dây cáp.
Trông bạn có vẻ khoái chí. Có gì vui thế?
Tôi vừa nghĩ về cái ngày chúng tôi tắt nhầm máy.
Ôi không! Chuyện gì đã xảy ra?
Tôi rút phích cắm, và đột nhiên cả văn phòng im bặt.
Đừng nói với tôi đó là máy chủ nhé.
Đúng là nó, và lúc đó giám đốc đang thuyết trình cho khách hàng.
Bạn thoát khỏi vụ đó bằng cách nào?
Tôi bước vào, thừa nhận, và mang cà phê cho mọi người trong lúc nó khởi động lại.
Hãy kể một câu chuyện vui hoặc bất ngờ trong đời đi làm của bạn.
nó xảy ra ở đâu và khi nào
khoảnh khắc mọi thứ trục trặc
mọi người đã phản ứng thế nào
Trong tuần đầu đi làm, tôi muốn tạo ấn tượng tốt, nên tôi ở lại muộn để làm xong một bài test. Khi xong việc, tôi dọn dẹp phòng thí nghiệm và tắt hết mọi thứ. Sáng hôm sau các đồng nghiệp đứng quanh một màn hình trống trơn. Tôi đã dừng một bài test chạy được chín ngày, và chỉ còn đúng một ngày nữa là xong. Tôi tưởng sẽ gặp rắc rối, nhưng sếp chỉ cười và đưa tôi một cây bút. Từ đó trên cái máy ấy có một tấm biển đỏ to, và chính tôi là người viết nó.

Mười năm trước, hầu như chẳng ai đoán trước được điều này.
Vẫn còn quá sớm để nói liệu điều này có kéo dài không.
Tôi còn nghi ngờ, nhưng sẵn sàng để được thuyết phục.
Công nghệ thì ấn tượng, nhưng đến giờ lợi ích thực tế còn hạn chế.
Nó sẽ không thay thế kỹ sư, nhưng chắc chắn sẽ thay đổi việc ta làm hằng ngày.
Người ta thường đánh giá quá cao hai năm tới và đánh giá thấp mười năm tới.
Vậy bạn có nghĩ một ngày nào đó máy móc sẽ viết hết code của chúng ta không?
Một phần thì chắc chắn rồi, nhưng vẫn phải có người quyết định nó nên làm gì.
Điều đó không làm bạn lo lắng à?
Không hẳn, vì hiểu vấn đề mới luôn là phần khó.
Thế còn an toàn thì sao?
Đó là lo ngại chính của tôi, vì ta không thể phê duyệt thứ mình không hiểu.
Thú vị đấy. Tối nay bạn có để xe tự lái đưa bạn về nhà không?
Trên đường cao tốc thì chắc là được, nhưng không phải qua khu phố cổ lúc trời mưa.
Công nghệ mới nào sẽ thay đổi công việc của bạn nhiều nhất, và đó có phải là điều tốt không?
nó đã làm được gì
nó không làm được gì
bạn chuẩn bị cho nó thế nào
Tôi tin rằng các công cụ viết code sẽ thay đổi công việc của tôi hơn bất cứ thứ gì khác. Chúng đã giúp tôi tiết kiệm thời gian với các bài test đơn giản và với tài liệu. Điều chúng không làm được là hiểu vì sao khách hàng muốn một thứ, hoặc nhận ra một yêu cầu vô lý. Nhìn chung tôi nghĩ đó là điều tốt, miễn là chúng ta tiếp tục kiểm tra kết quả. Tôi chuẩn bị bằng cách học review code kỹ hơn, vì sau này tôi sẽ làm việc đó nhiều hơn.

So với một năm trước, tôi phát biểu thường xuyên hơn nhiều.
Tôi đã tiến bộ rất nhiều, nhưng vẫn còn nhiều chỗ để cải thiện.
Điều tôi tự hào nhất là tôi đã không bỏ cuộc.
Từ giờ, tôi sẽ chọn mỗi lần một thói quen và kiên trì với nó.
Phần hay nhất là được nói chuyện với những người mà nếu không thì tôi chẳng bao giờ gặp.
Nếu được bắt đầu lại, tôi sẽ bớt sợ mắc lỗi hơn.
Đi được đến đây rồi, bạn cảm thấy thế nào?
Khá tốt, dù giờ tôi nghe ra những lỗi mà trước đây tôi chẳng bao giờ để ý.
Đó là dấu hiệu của tiến bộ, tin tôi đi. Bước ngoặt là gì?
Chắc là ngày tôi thôi chuẩn bị sẵn từng câu trong đầu.
Và lợi ích lớn nhất trong công việc là gì?
Giờ mọi người hỏi ý kiến tôi, vì cuối cùng tôi đã nói được nó thành lời.
Vậy bước tiếp theo của bạn là gì?
Tôi muốn thuyết trình một lần bằng tiếng Anh trước cuối năm.
Bạn sẽ khuyên gì cho một người vừa bắt đầu học tiếng Anh?
điều gì hiệu quả với bạn
điều gì phí thời gian
làm sao để duy trì
Tôi sẽ khuyên họ nói ngay từ ngày đầu tiên, dù thấy không thoải mái. Nhiều năm liền tôi chỉ làm bài tập trong sách, vậy mà vẫn không gọi nổi một ly cà phê mà không hoảng. Điều cuối cùng có hiệu quả là mỗi ngày nói thành tiếng mười lăm phút và nghe lại chính mình. Luyện mỗi ngày một chút tốt hơn là mỗi tuần học một lần vài tiếng. Và tôi sẽ nhắc họ rằng mọi người quan tâm đến điều bạn nói, không phải ngữ pháp hoàn hảo của bạn.
`;

// A block has 14 lines, or 19 when the lesson has a free talk.
export const parseBlocks = text => text.trim().split('\n\n').map(block => {
  const l = block.split('\n');
  return { repeat: l.slice(0, 6), turns: [6, 8, 10, 12].map(i => ({ them: l[i], you: l[i + 1] })), ...l.length > 14 && { question: l[14], hints: l.slice(15, 18), sample: l[18] }, lines: l.length };
});

// The situation of each role-play.
const SETUPS = `
Bạn gặp một đồng nghiệp trong ngày đầu đi làm.
Đến lượt bạn nói trong cuộc họp đứng hằng ngày.
Bạn nhờ một kỹ sư kỳ cựu giúp đỡ.
Một tester hỏi về lỗi mà bạn phụ trách.
Một đồng nghiệp đã review code của bạn.
Bạn tham gia một cuộc gọi video.
Bạn giới thiệu bo mạch của mình cho một vị khách.
Quản lý dự án muốn biết ngày hoàn thành.
Bạn báo cáo kết quả của một lần chạy test.
Yêu cầu của khách hàng chưa rõ ràng.
Hai người cùng nhau xem lại các yêu cầu.
Hai người cùng nhau tìm nguyên nhân của một vấn đề.
Quản lý của bạn không có mặt ở buổi test hôm qua.
Một người không rành kỹ thuật hỏi bạn một câu.
Bạn gặp một đồng nghiệp trong bếp của công ty.
Bạn đề xuất một thay đổi cho thiết kế.
Bạn không đồng ý với một kế hoạch.
Bạn gọi cho nhà cung cấp về một email.
Một khách hàng không hài lòng về một lỗi.
Bạn trả lời câu hỏi sau bài thuyết trình của mình.
Quản lý an toàn xem xét chức năng bạn làm.
Bạn lên kế hoạch cho sprint tiếp theo.
Bạn phải báo rằng mình sẽ trễ hạn.
Bạn giúp một người cài đặt máy tính.
Hai người cùng nhau chọn một con chip.
Bạn giải thích một biểu đồ trên màn hình của mình.
Bạn đang trong một buổi phỏng vấn xin việc.
Buổi phỏng vấn trở nên khó hơn.
Bạn nói chuyện với người hướng dẫn về mục tiêu của mình.
Cả đội nhìn lại một dự án.
Hai người cùng xem lưu lượng trên bus.
Hai người cùng đọc một bảng dữ liệu.
Bạn giải thích cách phần mềm được xây dựng.
Chương trình đã trở nên quá lớn so với con chip.
Hai người đã sửa cùng một tệp.
Bạn chuẩn bị phát hành một phiên bản mới.
Bạn xin quản lý cho nghỉ vài ngày.
Đây là lần đầu bạn đến phòng thí nghiệm.
Có người cần bạn giúp, nhưng bạn không có thời gian.
Bạn góp ý cho bài nói của một đồng nghiệp.
Bạn đến khách sạn vào buổi tối.
Bạn mời một vị khách đi ăn trưa.
Bạn có buổi trao đổi hằng năm với quản lý.
Bạn tìm giờ họp với một nước khác.
Cả đội ăn mừng khi dự án kết thúc.
Bạn bảo vệ một thiết kế trước cả đội.
Quản lý sản phẩm muốn nhiều hơn trong cùng thời gian.
Một khách hàng bực tức vì một vấn đề cứ lặp lại.
Bạn giải thích một lỗi nghiêm trọng sau khi đã giải quyết xong.
Một kỹ sư mới vào nghề đến hỏi bạn về một vấn đề.
Bạn điều hành một cuộc họp đang bị kéo dài.
Bạn xin ban quản lý cấp kinh phí.
Bạn thấy ước lượng của một đồng nghiệp quá thấp.
Bạn và một đồng nghiệp đang tránh mặt nhau.
Bạn nói về những điều có thể trục trặc trong một dự án.
Dây chuyền sản xuất đã dừng, và bạn đang nghe điện thoại.
Buổi phỏng vấn cuối là với trưởng bộ phận.
Bạn kể một câu chuyện trong giờ nghỉ uống cà phê.
Bạn nói chuyện với một người ở hội nghị.
Bạn cùng người hướng dẫn nhìn lại tiến bộ của mình.
`.trim().split('\n');

const WORK_PHRASES = {
  finalT: ['Tôi cần thêm một điểm đo trên bo mạch.', 'Chúng tôi đã phải gửi báo cáo cập nhật lúc khuya.', 'Chờ bo mạch khởi động xong rồi mới bắt đầu test.'],
  finalS: ['Công cụ gửi kết quả và đóng các tệp.', 'Cô ấy kiểm tra log và báo các lỗi.', 'Anh ấy test các driver và ghi log kết quả.'],
  finalK: ['Vui lòng để liên kết sao lưu trên bàn của bạn.', 'Kiểm tra clock và dừng ở bước tiếp theo.', 'Xem nhanh stack trace một chút.'],
  thin: ['Tôi nghĩ luồng thứ ba đáng để kiểm tra.', 'Cảm ơn cả hai bạn đã test kỹ lưỡng.', 'Tôi đã nghĩ cả hai phương pháp đều đáng để test.'],
  this: ['Đây là những giá trị khác mà họ đã thu thập.', 'Cái này tốt hơn cái họ có ở đó.', 'Có cách nào khác để thu thập các giá trị này không?'],
  sh: ['Cô ấy nên chia sẻ bản đặc tả trong buổi này.', 'Chúng tôi đã gửi sáu cảm biến đến cùng một cửa hàng.', 'Chúng ta có nên đẩy bản build mới lên server dùng chung không?'],
  ch: ['Mỗi chip có một checksum khớp với nó.', 'Chọn kênh cần theo dõi và chia sẻ nó.', 'Kiểm tra từng thay đổi trước khi bạn merge nhánh.'],
  z: ['Kích thước bằng không vì thiết kế bị sai.', 'Nó làm mất kết quả và phát sinh một ngoại lệ.', 'Vui lòng tăng kích thước bộ đệm lên mức tối đa.'],
  ee: ['Chúng ta cần sáu chân sạch trên mỗi linh kiện.', 'Anh ấy có để trường này trong danh sách không?', 'Chúng ta cần ba số đo sạch (không nhiễu) từ cảm biến này.'],
  ae: ['Lô vừa rồi có mười bộ chuyển đổi bị hỏng.', 'Người đàn ông đó đã gửi trả các linh kiện hỏng.', 'Gửi file map đã sửa về lại bàn test.'],
  lr: ['Vui lòng nạp lại đúng thư viện và chạy lại.', 'Đèn đỏ nghĩa là có vấn đề thật sự.', 'Vui lòng đọc log lỗi thật cẩn thận.'],
  clusters: ['Chạy script và quét các chuỗi văn bản.', 'Ba bước tiếp theo giải thích xung nhọn kỳ lạ đó.', 'Dừng luồng dữ liệu và tách các chuỗi thành từng khối.'],
  ed: ['Tôi đã test nó, sửa nó và đẩy code lên.', 'Chúng tôi đã đổi code và kiểm tra chuyện gì xảy ra.', 'Chúng tôi đã bắt đầu test và xem những gì đã thay đổi.'],
  stress: ['Chúng tôi phát triển một linh kiện cho thiết bị này.', 'Hãy cấu hình thanh ghi trước khi dùng bộ nhớ.', 'Hãy hiệu chuẩn bộ xử lý trước khi chạy test chẩn đoán.'],
  pb: ['Đặt chân nguồn trở lại đúng vị trí.', 'Đầu dò bắt được một xung trên bus.', 'Vui lòng dùng đầu dò đo cả hai chân trên bo mạch phía dưới.'],
};

// "word other-form: meaning". Every word in the lessons.
const WORDS = `
a an: một
about: về, khoảng
acceptable: chấp nhận được
accepted: đã chấp nhận
accepts: chấp nhận, chịu được
access: quyền truy cập, quyền dùng
accident: tai nạn
according: theo (according to: theo như)
achieved: đã đạt được
actual: thật sự, thực tế
actually: thực ra
adapters: bộ chuyển đổi
adapting: làm cho phù hợp
add: thêm
added: đã thêm
adds: thêm vào; (add up to) tổng cộng là
admit: thừa nhận
admitted: đã thừa nhận
advantage: ưu điểm
advice: lời khuyên
affected: bị ảnh hưởng
afraid: e rằng, sợ
after: sau
afternoon: buổi chiều
afterwards: sau đó
again: lại, lần nữa
against: chống lại, phản đối
agenda: chương trình họp
ago: trước đây
agree: đồng ý, thống nhất
agreed: đã đồng ý
agreeing: thống nhất, đồng ý
ahead: phía trước; (go ahead) cứ tiếp tục
aim: mục tiêu
air: không khí (over the air: qua mạng không dây)
airport: sân bay
alive: còn sống, còn hoạt động
all: tất cả
allows: cho phép
almost nearly: gần như, suýt
alone: một mình, riêng
along: dọc theo
already: đã rồi
also: cũng
alternative: phương án thay thế
although: mặc dù
always: luôn luôn
am are is be: thì, là, ở
amount: lượng, số lượng
amused: thích thú, buồn cười
and: và
angry: tức giận
annoying: khó chịu, phiền
another: một cái khác
answer: câu trả lời
answered: đã trả lời
answers: các câu trả lời; trả lời
any: bất kỳ
anybody: bất kỳ ai
anyone: bất kỳ ai
anything: bất cứ điều gì
anyway: đằng nào cũng, dù sao
apologise: xin lỗi
appeal: sức hấp dẫn
application: ứng dụng
approach: cách tiếp cận
approval: sự phê duyệt
approve: phê duyệt
area: lĩnh vực, khu vực
argue: tranh luận, lập luận
argued: đã tranh luận, đã lập luận
argument arguments: lý lẽ, lập luận
around: xung quanh
arrange: sắp xếp
arrive: đến nơi
arrives: đến nơi
as: như, với tư cách là; (as … as) bằng
ask asks: hỏi, yêu cầu
asked: đã hỏi, đã nhờ
asking: đang hỏi, đang đề nghị
assumptions: giả định
at: ở, tại, vào lúc
attach: đính kèm
attracted: đã thu hút
attractive: hấp dẫn
august: tháng Tám
automate: tự động hóa
automated: đã tự động hóa
automotive: thuộc ngành ô tô
autosar: AUTOSAR (kiến trúc phần mềm ô tô)
avoid: tránh
avoiding: đang tránh
awake: thức, tỉnh
away: đi xa, rời khỏi
b: B (chữ cái, phương án B)
back: trở lại, phía sau
background: nền; kiến thức nền
backup: bản sao lưu
bad: xấu, hỏng
badly: nặng nề, tệ
bag: cái túi
band: ban nhạc; dải
bank: ngân hàng
based: dựa trên
basic: cơ bản
basics: những phần cơ bản
batch: lô, đợt
bath: bồn tắm, việc tắm
battery: pin, ắc quy
beach: bãi biển
bear: con gấu
beat: đánh, đánh bại
because: bởi vì
become: trở nên
becomes: trở nên
becoming: đang trở thành, đang chuyển sang
bed: cái giường
beef: thịt bò
been: đã là, đã ở (dạng của be)
before: trước, trước khi
beforehand: trước đó
beg: van xin
began: đã bắt đầu
begin: bắt đầu
begins: bắt đầu
behaves: hoạt động, cư xử
behind: phía sau, chậm hơn
believe: tin
belong: thuộc về
below: bên dưới
bench: bàn (test)
bend: uốn cong, chỗ cong
benefit: lợi ích
benefits: các lợi ích
best: tốt nhất
bet: đặt cược
better: tốt hơn
between: ở giữa
big: to, lớn
bigger: lớn hơn
biggest: lớn nhất
bike: xe đạp, xe máy
bill: hóa đơn
bin: thùng rác
bit: một chút, mẩu nhỏ; bit
bite: cắn
blame: đổ lỗi
blank: trống, để trống
blinking: nhấp nháy
block: chặn; khối
blocker: điều cản trở công việc
blockers: điều cản trở công việc
blocking: đang cản trở
blocks: các khối
blue: màu xanh dương
boat: con thuyền
book: quyển sách
board: bo mạch
boards: các bo mạch
boot: khởi động (máy); giày ống
bootloader: bootloader (chương trình khởi động, nạp phần mềm)
borrowed: đã mượn
boss: sếp
both: cả hai
bothered: đã làm khó chịu
bothers: làm khó chịu
bottom: dưới cùng, đáy
bowl: cái bát
brake: phanh
brakes: phanh
branch: nhánh; cành cây
branches: các nhánh; cành cây
brave: dũng cảm, táo bạo
break: làm vỡ, chia nhỏ; giờ nghỉ
breakfast: bữa sáng
breaking: bị ngắt quãng, làm vỡ
breakpoint: điểm dừng (khi debug)
breathe: thở
breed: giống (loài), nhân giống
bride: cô dâu
briefly: trong thời gian ngắn
brilliant: xuất sắc
bring: mang đến
broke: đã làm hỏng, đã vỡ
broken: bị hỏng
brought: đã mang đến
buffer: bộ đệm
buffers: các bộ đệm
bug: lỗi phần mềm
bugs: các lỗi phần mềm
build: xây dựng; bản build
building builds: xây dựng, tạo bản build
built: đã xây dựng, được làm sẵn
bull: con bò đực
bus: bus truyền dữ liệu; xe buýt
busy: bận
but: nhưng
button: nút bấm
buttons button: nút bấm
buy: mua
buzz: tiếng vo ve
by: bằng, bởi; trước (thời hạn)
c: ngôn ngữ C
cable: dây cáp
cables: các dây cáp
calculated: đã được tính toán
calibrate: hiệu chuẩn
call: cuộc gọi, gọi
called: đã gọi; được gọi là
calling: đang gọi
calm: bình tĩnh
camera: máy quay, máy ảnh
can: có thể; lon
can't: không thể
cannot: không thể
canteen: căng tin
cap: nắp; mũ lưỡi trai
capacitors capacitor: tụ điện
car cars: xe ô tô
card: cái thẻ
care: sự chăm lo; quan tâm
careful: cẩn thận
carefully: một cách cẩn thận
carries: mang, chở
case: trường hợp
cases case: trường hợp
cash: tiền mặt
cat: con mèo
catch: bắt, nghe kịp
cause: nguyên nhân, gây ra
caused: đã gây ra
causes: các nguyên nhân; gây ra
celebrated: đã ăn mừng
celebrates: ăn mừng
central: trung tâm
certainly: chắc chắn
certificate: chứng chỉ
chair: cái ghế
chances: khả năng, cơ hội
change changes: thay đổi
changed: đã thay đổi
changing: đang thay đổi
channel: kênh
channels channel: kênh
charge: phụ trách (in charge); tính phí
chart: biểu đồ
chat: trò chuyện
cheap: rẻ
cheat: gian lận
check checks: kiểm tra
checked: đã kiểm tra
checking: việc kiểm tra
checklist: danh sách kiểm tra
checksum: mã tổng kiểm tra
chicken: thịt gà, con gà
chilli: ớt
chin: cằm
chip: con chip
chips: các con chip
choice: sự lựa chọn
choose: chọn
chop: chặt, thái
circles: các vòng tròn
city: thành phố
claim: lời khẳng định
clapped: đã vỗ tay
claw: móng vuốt
clean: sạch
cleaned: đã dọn sạch
clear: rõ ràng
cleared: đã xóa
clearer: rõ hơn
clearly: một cách rõ ràng
clock: xung nhịp; đồng hồ
close: đóng; gần
closed: đã đóng cửa
closer: gần hơn
closes: đóng
cloud: đám mây (điện toán)
code: mã nguồn
coffee: cà phê
cold: lạnh, nguội
colleague: đồng nghiệp
colleague's: của đồng nghiệp
colleagues: các đồng nghiệp
collect: thu thập
collected: đã thu thập
come: đến
comes: đến
comfortable: thoải mái, yên tâm
coming: đang đến
comment: góp ý, chú thích
comments: góp ý, chú thích
commit: commit (một lần lưu thay đổi code)
commits: các lần lưu code (commit)
common: phổ biến, thường gặp
communication: giao tiếp, truyền thông
compare compares: so sánh
compared: so với
comparison: sự so sánh
compiler: trình biên dịch
complete: đầy đủ, hoàn chỉnh
completely: hoàn toàn
component: linh kiện, thành phần
compromise: sự dung hòa, thỏa hiệp
computer computers: máy tính
concern: mối lo ngại
concerns: những mối lo ngại
condition: điều kiện (race condition: lỗi tranh chấp dữ liệu)
conference: hội nghị
confident: tự tin, chắc chắn
configuration: cấu hình
configure: thiết lập cấu hình
confirm: xác nhận
conflict conflicts: xung đột
confused: bối rối, thấy khó hiểu
confusing: gây rối, khó hiểu
congratulations: chúc mừng
connect: kết nối
connected: đã kết nối
connection: kết nối
connector: đầu nối
connectors connector: đầu nối
conscious: ý thức được, để ý đến
considered: đã xem xét
contain: chứa, bao gồm
contents: mục lục, nội dung
contradict: mâu thuẫn với
control controls: điều khiển
controller: bộ điều khiển
controlling: điều khiển
conversation: cuộc nói chuyện
convince: thuyết phục
convinced: đã thuyết phục
cooked: đã nấu
cooks: nấu
cooling: làm mát
copied: đã sao chép, gửi kèm
copies: các bản sao; sao chép
copy: sao chép
correct: đúng, chính xác
cost: tốn, chi phí
costs: có giá, tốn
could: có thể
couldn't: đã không thể
country: đất nước
course: khóa học; (of course) tất nhiên
cover: làm thay; che phủ
covered: đã bao phủ
crash: sự cố treo, sập; vụ va chạm
crashes: bị treo, bị sập
created: đã tạo ra
crisis: khủng hoảng
critical: cực kỳ quan trọng
criticise: chỉ trích
cup: cái cốc, cái tách
current: dòng điện; hiện tại
customer: khách hàng
customer's: của khách hàng
customers: khách hàng
cut: cắt giảm
cycles: chu kỳ
daily: hằng ngày
damage: thiệt hại
damaged: bị hư hỏng
dan: Dan (tên người)
dare: dám
data: dữ liệu
datasheet: bảng dữ liệu của linh kiện
date: ngày tháng
day days: ngày
deadline: hạn chót
deal: xử lý (deal with); thỏa thuận
debug: gỡ lỗi
debugger: bộ gỡ lỗi
decide: quyết định
decided: đã quyết định
deciding: việc quyết định
decision: quyết định
deep: sâu
defensive: phòng thủ
definitely: chắc chắn, dứt khoát
definition: định nghĩa
degrees degree: độ
delay: sự chậm trễ
delayed: bị chậm, bị hoãn
delays: những lần chậm trễ
delicious: ngon
deliver: bàn giao
delivered: đã giao
delivery: việc bàn giao, giao hàng
demonstration: buổi trình diễn
den: hang thú
department: bộ phận, phòng ban
depend: phụ thuộc
depends: phụ thuộc
describe: mô tả
design: thiết kế
desk: bàn làm việc
detail: chi tiết
details: chi tiết
develop: phát triển
developed: đã phát triển
developer: lập trình viên
device: thiết bị
devices: các thiết bị
diagnostic: thuộc chẩn đoán
diagram: biểu đồ, sơ đồ
did: đã làm; (trợ động từ quá khứ)
didn't: đã không
difference: sự khác biệt
different: khác
differently: theo cách khác
difficult: khó
dinner: bữa tối
dip: nhúng; chỗ trũng
directly: trực tiếp
director: giám đốc
disadvantage: nhược điểm
disagree: không đồng ý
disagreed: đã bất đồng
disaster: thảm họa
discovered: đã phát hiện
discuss: thảo luận
discussing: đang thảo luận
dish: cái đĩa, món ăn
dishes: các món ăn
display: màn hình; hiển thị
do does: làm; (trợ động từ)
document: ghi lại thành tài liệu
documentation: tài liệu kỹ thuật
documents: các tài liệu
doesn't don't: không
doing: đang làm
done: xong
door: cánh cửa
doubled: tăng gấp đôi
doubt: nghi ngờ
doubts: những nghi ngờ
dough: bột nhào
down: xuống
download: tải xuống, nạp chương trình
doze: ngủ gật
draw: vẽ
drive: lái xe
driver: trình điều khiển (driver); người lái xe
drivers: các trình điều khiển (driver); những người lái xe
driving: đang lái xe
drop: bỏ bớt; làm rơi
dropped: đã tụt xuống, đã rơi
drops: giảm xuống, rơi
during: trong lúc
each: mỗi
earlier: sớm hơn
early: sớm
easier: dễ hơn
easy: dễ
eat: ăn
eating: ăn
edge: cạnh, biên (edge case: trường hợp biên)
edit: chỉnh sửa
effort: công sức
eight: tám
electric: chạy điện
eleven: mười một
else: khác, nữa
email: thư điện tử
emails: các thư điện tử
embedded: nhúng
empty: rỗng, trống
end: kết thúc, cuối
ended: đã kết thúc
ends: kết thúc
engineer: kỹ sư
engineers: các kỹ sư
english: tiếng Anh
enjoy: thích, tận hưởng
enjoyed: đã thích, tận hưởng
enough: đủ
error errors: lỗi
estimate: ước lượng
even: thậm chí, ngay cả
evening: buổi tối
evenings: các buổi tối
ever: từng, bao giờ
every: mỗi, mọi
everybody: tất cả mọi người
everyone: mọi người
everything: mọi thứ
exact: chính xác
exactly: một cách chính xác
example: ví dụ
examples: các ví dụ
except: ngoại trừ
exception: ngoại lệ
exciting: thú vị, hào hứng
excuses: lời viện cớ
exercises: bài tập
existing: có sẵn
expect: mong đợi
expected: như mong đợi
expensive: đắt
experience: kinh nghiệm
explain: giải thích
explained: đã giải thích
extra: thêm, phụ
eyes: đôi mắt
face: khuôn mặt; đối mặt
face-to-face: trực tiếp, mặt đối mặt
faces: các khuôn mặt
factory: nhà máy
facts: dữ kiện, sự thật
fail fails: thất bại, bị lỗi
failed: đã thất bại, bị lỗi
failure: sự thất bại, hỏng hóc
failures: các lỗi, hỏng hóc
fair: công bằng, hợp lý
fairly: công bằng
faith: niềm tin
falls: giảm, rơi
family: gia đình
famous: nổi tiếng
far: xa; (so far) đến giờ
fast: nhanh
faster: nhanh hơn
fault: lỗi, sự cố
faults: các lỗi, sự cố
feature: tính năng
features: các tính năng
fed: được cho ăn, được làm mới (dạng thứ ba của feed)
fee: phí
feedback: góp ý, phản hồi
feel feels: cảm thấy
feelings: cảm xúc
feet: bàn chân (số nhiều); feet (đơn vị đo)
fell: giảm, rơi (quá khứ của fall)
few: một vài
fewer: ít hơn
field: trường dữ liệu; cánh đồng
fifteen: mười lăm
fifty: năm mươi
fight: cãi nhau, đánh nhau
fighting: đang tranh giành, đánh nhau
figure: con số, số liệu
figures: các con số, số liệu
file: tệp
files: các tệp
fill: làm đầy, điền
filter: bộ lọc
finally: cuối cùng
find: tìm thấy
finding: việc tìm ra
finds: tìm ra
fine: ổn, tốt
finish: hoàn thành
finished: đã hoàn thành
firmware: phần mềm nhúng trong thiết bị
first: đầu tiên
fish: cá
five: năm (số 5)
fix fixes: sửa; bản sửa
fixed: đã sửa
flag: cờ (biến báo trạng thái); lá cờ
flash: bộ nhớ flash; lóe sáng
flashing: đang nạp chương trình
flight: chuyến bay
fluent: trôi chảy
focused: tập trung
folder: thư mục
follow: đi theo, hiểu theo
food: đồ ăn
foot: bàn chân
for: cho, trong (khoảng thời gian)
forget: quên
forgot: đã quên
forty: bốn mươi
forward: về phía trước; (look forward to) mong chờ
found: đã tìm thấy
four: bốn
fourth: thứ tư (số thứ tự)
frame: khung (dữ liệu)
free: rảnh; miễn phí
freed: đã giải phóng
fresh: tươi
friday: thứ Sáu
fridays friday: thứ Sáu
friends: bạn bè
fright: sự hoảng sợ
from: từ
front: phía trước
frustrated: bực bội
full: đầy, đầy đủ
function functions: hàm, chức năng
functional: chức năng (functional safety: an toàn chức năng)
funny: buồn cười
fuse: cầu chì
future: tương lai
gas: khí ga; xăng
gather: thu thập
gathered: đã thu thập
gave: đã đưa; (gave up) đã từ bỏ
general: chung chung
generate: sinh ra, tạo ra
generated: được sinh ra
germany: nước Đức
get: nhận được, lấy
gets: nhận được, trở nên
getting: đang trở nên, đang nhận được
give: đưa, cho
given: xét đến; được đưa
gives giving: đưa, cho
glad: vui mừng
glass: thủy tinh, cái ly
glasses: kính đeo mắt
global: toàn cục
go: đi
goal: mục tiêu
goals: các mục tiêu
goes: đi, đi tới
going: đang đi
gone: đã đi, đã biến mất
good: tốt
got: đã nhận được, có
grab: lấy nhanh, chộp lấy
grammar: ngữ pháp
grass: cỏ
gray: màu xám
great: tuyệt vời
green: màu xanh lá
grew: đã lớn lên, tăng lên
grilled: nướng
grin: cười toe toét
group: nhóm
grow: phát triển, lớn lên
grown: đã lớn lên, tăng lên
guess: lời đoán
guesses: những lần đoán
habit: thói quen
had: đã có
half: một nửa
hand: bàn tay; (on the other hand) mặt khác
handed: đã trao, đã đưa
handle: xử lý; tay cầm
handled: đã xử lý, đã điều hành
handling: xử lý
happen: xảy ra
happened: đã xảy ra
happening: đang xảy ra
happens: xảy ra
happy: vui, hài lòng
hard: khó, vất vả
harder: khó hơn
hardest: khó nhất
hardly: hầu như không
hardware: phần cứng
has have: có; đã (thì hoàn thành)
haven't: chưa
having: đang có, đang dùng
he: anh ấy, ông ấy
he'll: anh ấy sẽ
he's: anh ấy là, anh ấy đang
head: cái đầu
hear: nghe
heard: đã nghe
heat: nhiệt
heavy: nặng
help: giúp đỡ
helped: đã giúp
helps: giúp, có ích
herbs: rau thơm
here: ở đây
hi hello hey: chào, xin chào
hides: che giấu
high: cao
highest: cao nhất
him: anh ấy (tân ngữ)
his: của anh ấy
history: lịch sử
hit: đánh trúng
holiday: kỳ nghỉ
home: nhà
honest: trung thực
hoped: đã hy vọng
hot: nóng
hotel: khách sạn
hour: giờ, tiếng đồng hồ
hours: các giờ, tiếng đồng hồ
house: ngôi nhà
how: như thế nào
however: tuy nhiên; dù thế nào
hurry: sự vội vàng
hurt: làm bị thương, đau
hurts: làm tổn hại, ảnh hưởng xấu
i: tôi
i'd: tôi muốn, tôi sẽ (I would)
i'll: tôi sẽ
i'm: tôi là, tôi đang
i've: tôi đã
ice: nước đá
idea ideas: ý tưởng
ideally: lý tưởng nhất là
identifier: mã định danh
if: nếu, liệu
ill: bị ốm
important: quan trọng
impression: ấn tượng
impressive: ấn tượng
improve: cải thiện
improved: đã cải thiện
improvement: sự cải thiện
in: trong, ở trong
inbox: hộp thư đến
include: bao gồm
inform: thông báo
information: thông tin
input: đầu vào
install: cài đặt
installed: đã cài đặt
instead: thay vào đó
instructions: hướng dẫn
integration: sự tích hợp
interesting: thú vị
interface: giao diện
international: quốc tế
interrupt: ngắt; làm gián đoạn
interrupting: ngắt lời
interview: cuộc phỏng vấn
into: vào trong, thành
introduce: đưa ra, giới thiệu
invest: đầu tư
invitation: lời mời
invite: mời
involve: cho tham gia
iron: mỏ hàn (soldering iron); bàn là
isn't: không phải là
issues: các vấn đề
it: nó
it's: nó là, nó đang
its: của nó
itself: chính nó
japan: Nhật Bản
job: công việc
join: tham gia
joined: đã tham gia
june: tháng Sáu
junior: mới vào nghề, cấp dưới
just: vừa mới, chỉ
keep keeps: giữ
kept: đã giữ; (kept doing) cứ liên tục
key: chìa khóa, phím
kids: trẻ con, các con
kill: giết; dừng hẳn (tiến trình)
kilobytes: kilobyte (đơn vị bộ nhớ)
kind: loại; tử tế
kinds: các loại
kitchen: nhà bếp
knee: đầu gối
knew: đã biết
know: biết
knowledge: kiến thức
known: đã biết
lab: phòng thí nghiệm
label: dán nhãn; nhãn
ladder: cái thang
lake: hồ
land: đất liền, hạ cánh
lane: làn đường
language: ngôn ngữ
languages: các ngôn ngữ
laptop: máy tính xách tay
large: lớn
larger: lớn hơn
last: cuối, vừa qua
late: muộn, trễ
later: sau này, muộn hơn
latest: mới nhất
lather: bọt xà phòng
laughed: đã cười
lay: đặt, để nằm
layer: lớp, tầng
layers: các lớp
lead: dẫn dắt
lean: nghiêng về
learn: học
learned: đã học được
learning: đang học
least: ít nhất
leave: rời đi, để lại
leaves: rời đi, khởi hành
led: đã dẫn dắt (quá khứ của lead)
leds: đèn LED
left: bên trái
lend: cho mượn
less: ít hơn
let: để, cho phép
let's: chúng ta hãy
lets: cho phép
library: thư viện
life: cuộc sống
light: đèn, ánh sáng
lights: các đèn
like: thích; giống như
likely: có khả năng xảy ra
lime: quả chanh
limit: giới hạn
limited: hạn chế
limits: các giới hạn
line: đường, dòng
link: liên kết
list: danh sách
listen: lắng nghe
listened: đã lắng nghe
listening: đang lắng nghe, việc nghe
lists: liệt kê; các danh sách
little: một chút, nhỏ
live: sống
load: tải; nạp
local: địa phương
lock: khóa
log logs: nhật ký (log)
logging: ghi log
logic: logic, phần xử lý
long: dài, lâu
longer: dài hơn, lâu hơn
longest: dài nhất
look: nhìn, xem
looked: đã nhìn, đã xem
looking: đang nhìn, đang tìm
looks: trông có vẻ
loop: vòng lặp
loose: lỏng
lose: làm mất
loses: làm mất
losing: đang mất
lost: đã mất
lot: nhiều
loud: to (âm thanh)
lovely: đáng yêu, tuyệt vời
low: thấp
low-level: cấp thấp (gần phần cứng)
lower: thấp hơn, dưới
lowers: làm giảm
lowest: thấp nhất
luck: may mắn
lucky: may mắn
lunch: bữa trưa
lunchtime: giờ ăn trưa
machine machines: máy móc
made: đã làm, đã tạo ra
main: chính
make makes: làm, tạo ra
making: đang làm, việc tạo ra
mall: trung tâm mua sắm
man: người đàn ông
manage: xoay xở được, quản lý
management: ban quản lý
manager: người quản lý
manual: tài liệu hướng dẫn
many: nhiều
map: bản đồ; file map (bản đồ bộ nhớ)
march: tháng Ba
marsh: đầm lầy
mash: nghiền nát
massive: rất lớn
mat: tấm thảm
match: khớp, phù hợp; trận đấu
matching: khớp nhau
math: môn toán
matters: quan trọng, có ý nghĩa
maximum: tối đa
may: có thể; tháng Năm
maybe: có lẽ
me: tôi (tân ngữ)
meal: bữa ăn
mean means: có nghĩa là
meant: đã có ý, đã có nghĩa là
measure: đo
measured: đã đo
mechanical: thuộc cơ khí
meet: gặp; đáp ứng
meeting meetings: cuộc họp
memory: bộ nhớ, trí nhớ
men: những người đàn ông
mentor: người hướng dẫn
merge: gộp, hợp nhất
merged: đã gộp, đã hợp nhất
mesh: lưới
mess: sự bừa bộn
message: tin nhắn, bản tin
messages: các tin nhắn, bản tin
met: đã gặp
methods: các phương pháp
microcontroller microcontrollers: vi điều khiển
microphone: micro
microseconds: micro giây
middle: ở giữa
might: có thể (không chắc)
mill: cối xay, nhà máy xay
mind: tâm trí
mine: của tôi
minus: âm, trừ
minute minutes: phút
misbehaves: hoạt động sai, trục trặc
misread: hiểu sai, đọc nhầm
miss: lỡ, trễ (miss the deadline: trễ hạn)
missed: đã bỏ lỡ, trễ
missing: bị thiếu
mistake: sai lầm
mistakes: các sai lầm
mix: sự kết hợp
mode: chế độ
module: mô-đun
modules: mô-đun
moment: khoảnh khắc, lúc này
monday: thứ Hai
money: tiền
month: tháng
months: các tháng
moral: bài học (của câu chuyện)
more: nhiều hơn, thêm
morning: buổi sáng
most: hầu hết, nhất
motor: động cơ
motors motor: động cơ
motorway: đường cao tốc
mouse: con chuột
mouth: cái miệng
move: di chuyển, chuyển
moved: đã di chuyển, đã chuyển
moving: đang chuyển động
much: nhiều
must: phải
mute: tắt tiếng
my: của tôi
myself: chính tôi
name: tên
names: các tên
naming: cách đặt tên
narrow: hẹp; (narrow down) khoanh vùng
near: gần
necessary: cần thiết
need needs: cần
needed: cần, được cần đến
negotiate: thương lượng
nervous: hồi hộp, lo lắng
network: mạng
never: không bao giờ
new: mới
news: tin tức
next: tiếp theo
nice: tốt đẹp, dễ chịu
night: ban đêm
nights: các đêm
nine: chín
ninety: chín mươi
no: không
nobody: không ai
node: nút (trong mạng)
noise: tiếng ồn
none: không có cái nào
noodle noodles: mì, bánh phở
noon: buổi trưa
normal: bình thường
not: không
note: ghi chú
notes: ghi chú
nothing: không có gì
notice notices: để ý, nhận ra
noticed: đã để ý, nhận thấy
now: bây giờ
nowhere: không nơi nào
number: con số
numbers: các con số
nutshell: vỏ hạt; (in a nutshell) nói ngắn gọn
objection: sự phản đối
obvious: hiển nhiên
of: của, trong số
off: tắt; rời khỏi
offer: đề nghị, đưa ra
office: văn phòng
offline: ngoại tuyến; trao đổi riêng sau
often: thường xuyên
oh: ồ
okay: được, đồng ý
old: cũ, già
older: cũ hơn, già hơn
oldest: cũ nhất, già nhất
on: trên; bật; vào (ngày)
once: một lần, có lần
one: một
one-page: dài một trang
online: trực tuyến
only: chỉ
open: mở; cởi mở
openly: một cách cởi mở
operating: vận hành; (operating system) hệ điều hành
operation: sự hoạt động, vận hành
opinion: ý kiến
optimistic: lạc quan
option options: lựa chọn
or: hoặc
order: gọi món, đặt hàng; thứ tự
orders: mệnh lệnh; đơn hàng
oscilloscope: máy hiện sóng
other: khác
others: những cái khác, người khác
otherwise: nếu không thì
our: của chúng tôi, của chúng ta
out: ra ngoài; hết
outside: bên ngoài
over: qua, trên
overall: nhìn chung
overestimate: đánh giá quá cao
overflow: tràn (stack overflow: tràn ngăn xếp)
overflowed: bị tràn
own: của riêng mình
pack: đóng gói
packed: được đóng gói
page: trang
paint: sơn
pair: một cặp, một đôi
pairs: các cặp
pan: cái chảo
panicking: hoảng loạn
parallel: song song
park: tạm gác lại; đỗ xe
part: phần, bộ phận
parts: các phần, các bộ phận
pass: qua, đạt; chuyển
passed: đã qua, đã đạt
passport: hộ chiếu
pat: vỗ nhẹ
path: đường dẫn, lối đi
patience: sự kiên nhẫn
pay: trả tiền
pea: hạt đậu Hà Lan
peach: quả đào
peak: đỉnh, điểm cao nhất
peas: đậu Hà Lan
pen: cây bút
people: mọi người
people's: của mọi người
percent: phần trăm
perfect: hoàn hảo
perfectly: một cách hoàn hảo
perhaps: có lẽ
person: người
pessimistic: bi quan
pet: thú cưng
phone: điện thoại
photo: tấm ảnh
pick: chọn, nhặt
picked: đã nhặt, đã bắt được
picture: bức tranh, hình ảnh
pictures: các hình ảnh
piece: mảnh, miếng
pig: con lợn
pill: viên thuốc
pin: chân (linh kiện); cái ghim
pins: các chân (linh kiện); những cái ghim
pit: cái hố
pizza: bánh pizza
place: nơi, chỗ
plan: kế hoạch
planned: đã lên kế hoạch
planning: đang lên kế hoạch
plant: nhà máy
plants: cây cối
plate: cái đĩa; (on my plate) việc phải làm
play plays: chơi
played: đã chơi
please: làm ơn, vui lòng
pleased: hài lòng
plenty: nhiều, dư dả
plug: phích cắm
point points: điểm, ý chính
pointer: con trỏ
pole: cái cột
politely: một cách lịch sự
position: vị trí
possible: có thể, khả thi
power: nguồn điện, công suất
practical: thực tế
practise: luyện tập
practised: đã luyện tập
practising: đang luyện tập
predicted: đã dự đoán
prefer: thích hơn
preference: sự yêu thích, lựa chọn
prepare: chuẩn bị
prepared: đã chuẩn bị, sẵn sàng
preparing: đang chuẩn bị
present: trình bày; hiện tại
presentation: bài thuyết trình
presenting: đang thuyết trình
press: nhấn
pressure: áp lực
pretty: khá; xinh đẹp
previous: trước đó
price: giá tiền
pride: niềm tự hào
print: in
printed: đã in, được in
priority: sự ưu tiên
private: riêng tư
prize: giải thưởng
probably: có lẽ, chắc là
probe: đầu dò
problem: vấn đề
problems: các vấn đề
processor: bộ xử lý
product: sản phẩm
production: sản xuất
products: sản phẩm
program: chương trình
progress: tiến độ, tiến bộ
project: dự án
projects: các dự án
promise: hứa
promised: đã hứa
proper: đúng đắn, đàng hoàng
protect: bảo vệ
protected: được bảo vệ
proud: tự hào
proudest: tự hào nhất
prove: chứng minh
provided: miễn là; được cung cấp
publish: phát hành, công bố
pull: kéo
pull-up: điện trở kéo lên
pulled: đã kéo, đã rút
pulse: xung
push: đẩy
pushed: đã đẩy
put: đặt, để
puts: đặt, để
python: ngôn ngữ Python
question questions: câu hỏi
quick: nhanh
quicker: nhanh hơn
quickly: một cách nhanh chóng
quiet: yên tĩnh
quite: khá, hoàn toàn
race: cuộc đua
racer: tay đua
rain: mưa
rained: đã mưa
raise: nâng lên, tăng
raises: nâng lên; phát sinh (lỗi)
ram: RAM (bộ nhớ)
ran: đã chạy
rang: reo (quá khứ của ring)
range: khoảng, phạm vi
rare: hiếm
rarely: hiếm khi
rate: tốc độ, tỉ lệ
rather: thà, khá là
razor: dao cạo
reach: đạt tới, với tới
react: phản ứng
reacted: đã phản ứng
reaction: phản ứng
read reads: đọc
reading: đang đọc
readings: các số đo
ready: sẵn sàng
real: thật
realistically: xét theo thực tế
really: thực sự
reason: lý do
receipt: biên lai
receive: nhận
received: đã nhận
recent: gần đây
reckon: cho là, đoán là
recommend: đề xuất, khuyên
record: ghi lại
recorded: đã ghi lại
red: màu đỏ
reduce: làm giảm
reduces: làm giảm
register registers: thanh ghi; đăng ký
regretted: đã hối tiếc
related: có liên quan
release: bản phát hành; phát hành
released: đã phát hành
reliable: đáng tin cậy
relief: sự nhẹ nhõm
reload: nạp lại
remember: nhớ
remind: nhắc nhở
reminds: làm nhớ ra
remotely: từ xa
removed: đã gỡ bỏ
removing: gỡ bỏ, loại bỏ
repeat: lặp lại
repeated: đã lặp lại
replace: thay thế
replaced: đã thay thế
reply: trả lời
report reports: báo cáo, báo lại
reproduce: tái hiện
request: yêu cầu, đề nghị
requirement requirements: yêu cầu (kỹ thuật)
rerun: chạy lại
reservation: việc đặt chỗ
reserve: đặt trước
reset: đặt lại, khởi động lại
resetting: đang bị khởi động lại
resistance: điện trở
resolved: đã giải quyết
resource: tài nguyên
respect: tôn trọng
responding: đang phản hồi
response: phản hồi
responsibility: trách nhiệm
responsible: chịu trách nhiệm
rest: phần còn lại; nghỉ ngơi
restart restarts: khởi động lại
restarted: đã khởi động lại
restaurants: các nhà hàng
restoring: việc khôi phục
result results: kết quả
retire: nghỉ hưu
review: xem xét, đánh giá
reviewed: đã xem xét, đã review
reviewing: xem lại
reviews: các lần review; xem xét
revisit: xem lại
rewrite: viết lại
rice: cơm, gạo
rich: giàu
right: đúng; bên phải
ring: reo chuông; chiếc nhẫn
rise rises: tăng lên
risk: rủi ro
risky: rủi ro
river: con sông
road: con đường
rock: hòn đá
role: vai trò
roll: lăn (roll back: quay lại bản trước)
room: căn phòng; chỗ trống
root: gốc, gốc rễ
roughly: khoảng chừng
round: vòng quanh; tròn
row: hàng, dãy
rule: quy tắc; (rule out) loại trừ
ruled: (ruled out) đã loại trừ
rules: các quy định
run: chạy; lần chạy
running: đang chạy
runs: chạy; các lần chạy
sad: buồn
safe: an toàn
safety: sự an toàn
said: đã nói
salary: tiền lương
sales: bộ phận bán hàng
same: giống nhau, cùng
sat: đã ngồi
saturday: thứ Bảy
save: tiết kiệm, lưu
saved: đã tiết kiệm, đã lưu
saves: tiết kiệm, lưu
saving: lưu
saw: đã nhìn thấy
say: nói
says: nói
scan: quét
scare: làm sợ
schedule: lịch trình
scheduler: bộ lập lịch
school: trường học
scope: máy hiện sóng
screen: màn hình
screens: các màn hình
script: kịch bản lệnh (script)
sea: biển
seal: con hải cẩu; con dấu; niêm phong
search: tìm kiếm
seat: chỗ ngồi
second: giây; thứ hai
seconds: giây
section: mục, phần
security: an ninh (cửa kiểm tra an ninh)
see: nhìn thấy, hiểu
seem seems: có vẻ
seemed: đã có vẻ
seen: đã thấy
sees: nhìn thấy
select: chọn
self: bản thân
sell: bán
send sends: gửi
sending: đang gửi
senior: cấp cao, kỳ cựu
sense: ý nghĩa; (make sense) hợp lý
sensor sensors: cảm biến
sent: đã gửi
sentence sentences: câu
separate: riêng biệt
serial: nối tiếp
serious: nghiêm trọng
server: máy chủ
service: dịch vụ
services: các dịch vụ
session: buổi, phiên
set: đặt, thiết lập
sets: đặt, ghi
setting settings: cài đặt
setup: việc thiết lập
seven: bảy
seventy: bảy mươi
several: một vài, nhiều
shall: sẽ; (shall we) chúng ta … nhé
shame: sự xấu hổ; điều đáng tiếc
share: chia sẻ
shared: dùng chung, được chia sẻ
sharp: sắc, nhọn
sharply: mạnh, đột ngột
shave: cạo (râu)
she: cô ấy, chị ấy
sheep: con cừu
sheet: tờ giấy, bảng
shelf: cái kệ
shell: vỏ (sò, trứng)
shin: ống chân
shine: tỏa sáng
ship: con tàu; gửi hàng
shipped: đã gửi đi, đã xuất xưởng
shock: cú sốc, điện giật
shoe: chiếc giày
shoes: đôi giày
shop: cửa hàng
short: ngắn
shorter: ngắn hơn
should: nên
should've: đáng lẽ nên
shouldn't: không nên
shouted: đã quát, đã hét
show shows: cho xem, cho thấy
showed: đã cho thấy, đã lộ ra
shuts: đóng; (shuts down) tắt
sick: bị ốm
side: bên, phía
sides: các bên
sigh: thở dài
sign: biển báo, ký tên
signal: tín hiệu
signals: các tín hiệu
silent: im lặng
similar: giống nhau, tương tự
simple: đơn giản
simpler: đơn giản hơn
simplest: đơn giản nhất
sin: tội lỗi
since: kể từ
single: đơn lẻ, duy nhất
sink: bồn rửa; chìm
sip: nhấp một ngụm
sit: ngồi
site: địa điểm
sits: nằm ở, ngồi
situation: tình huống
six: sáu
size: kích thước
sketch: bản phác thảo
skill: kỹ năng
skip: bỏ qua
sleep: ngủ
slide: trang trình chiếu
slides slide: slide trình chiếu
slightly: hơi, một chút
slow: chậm
slower: chậm hơn
slowly: một cách chậm rãi
slows: làm chậm lại
small: nhỏ
smaller: nhỏ hơn
so: vì vậy
sock: chiếc tất
software: phần mềm
solid: vững chắc
solution: giải pháp
solve: giải quyết
solved: đã giải quyết
some: một vài, một ít
somebody: ai đó
someone: ai đó
something: điều gì đó
sometimes: đôi khi
soon: sớm
sooner: sớm hơn
soothe: xoa dịu, làm dịu
sorry: xin lỗi
sort: (sort out) giải quyết; loại
sounds: nghe có vẻ; âm thanh
soup: món súp
space: chỗ trống, không gian
spare: dự phòng
spark: tia lửa
speak: nói
speaking: đang nói, việc nói
specific: cụ thể
specification: bản đặc tả
speed: tốc độ
spend: dành (thời gian), tiêu (tiền)
spent: đã dành (thời gian), đã tiêu
spicy: cay
spike: xung nhọn, sự tăng vọt
spin: quay tròn
split: chia tách
spoken: đã nói; bằng lời nói
spring: mùa xuân
sprint: đợt làm việc ngắn (sprint)
sprints sprint: sprint (một vòng làm việc ngắn)
stable: ổn định
stack: ngăn xếp; chồng
stand-up: họp đứng ngắn hằng ngày
standing: đang đứng
start: bắt đầu
started: đã bắt đầu
starting: đang bắt đầu
starts: bắt đầu
state: trạng thái
station: nhà ga
status: trạng thái
stay: ở lại, giữ nguyên
stayed: đã ở lại
staying: việc giữ, ở lại
stays: giữ nguyên
steel: thép
step steps: bước
stepped: đã đi từng bước
stick: (stick to) kiên trì với; dính
still: vẫn
stood: đã đứng, đã nằm ở
stop stops: dừng lại
stopped: đã dừng
store: lưu trữ
story: câu chuyện
straight: thẳng; ngay lập tức
strange: kỳ lạ
strategy: chiến lược
stream: dòng dữ liệu; con suối
street: đường phố
streets: đường phố
strength: điểm mạnh
stress: sự căng thẳng; chịu tải
stressful: căng thẳng
strict: nghiêm ngặt
strike: cuộc đình công
strings: các chuỗi ký tự
strong: mạnh
strongest: mạnh nhất
structure: cấu trúc
stuck: bị kẹt
study: học
style: phong cách
success: thành công
such: như vậy; (such as) chẳng hạn như
suddenly: đột nhiên
sue: kiện ra tòa
sued: đã kiện
suffer: chịu ảnh hưởng xấu, chịu đựng
suggest: đề xuất
sum: tổng; (sum up) tóm lại
summary: bản tóm tắt
sunday: Chủ nhật
supplier: nhà cung cấp
supply: nguồn cấp
suppose: giả sử
sure: chắc chắn
surprised: ngạc nhiên
surprises: những điều bất ngờ
surprising: đáng ngạc nhiên
surprisingly: một cách bất ngờ
swim: bơi
switch switches: công tắc; chuyển đổi
switched: đã bật tắt, đã chuyển
symptom: triệu chứng
system systems: hệ thống
table: bảng; cái bàn
tables: các bảng; các bàn
tag: gắn tag, nhãn
tagged: đã gắn tag
take: lấy, nhận, mất (thời gian)
takes: chiếm, mất (thời gian)
taking: việc dành, việc lấy
talk: nói chuyện; bài nói
talked: đã nói chuyện
talking: đang nói chuyện
talks: nói chuyện, giao tiếp
tan: rám nắng, màu nâu nhạt
tank: cái bể, xe tăng
targets: nền tảng đích, mục tiêu
task tasks: công việc, tác vụ
taught: đã dạy
taxi: xe taxi
team: đội, nhóm
teams: các nhóm
technical: thuộc kỹ thuật
technology: công nghệ
tell: nói cho biết
temperature: nhiệt độ
ten: mười
tend: có xu hướng
tenth: một phần mười, thứ mười
term: thuật ngữ
terms: cách diễn đạt, thuật ngữ
terrible: kinh khủng
test: bài kiểm thử, kiểm thử
tests: các bài kiểm thử
tested: đã kiểm thử
tester: người kiểm thử
testers: người kiểm thử
testing: việc kiểm thử
text: văn bản, chữ
thai: Thái Lan (món Thái)
than: hơn (so sánh)
thank: cảm ơn
thanking: cảm ơn
thanks: cảm ơn
that: cái đó; rằng
that's: đó là
the: (mạo từ) cái đã được nhắc đến
their: của họ
them: họ, chúng (tân ngữ)
then: sau đó, khi đó
there: ở đó; (there is) có
there's: có
these: những cái này
they: họ, chúng
they'd: họ sẽ, họ đã
they'll: họ sẽ
they're: họ là, họ đang
they've: họ đã
thick: dày
thin: mỏng
thing: điều, vật
things: mọi thứ, đồ vật
think: nghĩ
thinking: đang nghĩ, đang định
third: thứ ba (số thứ tự)
thirty: ba mươi
this: cái này
thorough: kỹ lưỡng
those: những cái đó
though: mặc dù
thought: đã nghĩ
thoughts: suy nghĩ, ý kiến
thread: luồng (chương trình); sợi chỉ
three: ba
threw: đã ném, đã vứt
thrilled: rất vui, phấn khích
through: xuyên qua
thumb: ngón tay cái
thursday: thứ Năm
ticket: phiếu công việc; vé
tidied: đã dọn dẹp
tie: buộc; cà vạt
tight: chật, sát (thời hạn)
time: thời gian
timeout: thời gian chờ tối đa
timer: bộ đếm thời gian
times: lần
timing: sự canh thời gian
tin: thiếc, hộp thiếc
tired: mệt mỏi
to: đến, tới; để
today: hôm nay
together: cùng nhau
told: đã nói, đã báo
tomorrow: ngày mai
tonight: tối nay
too: quá, cũng
took: đã mất (thời gian), đã lấy
tool: công cụ
tools: các công cụ
top: hàng đầu, đỉnh
topic: chủ đề
topics: các chủ đề
touch touches touching: chạm vào
towards: về phía
town: thị trấn, khu phố
trace: dấu vết; bản ghi vết (stack trace)
track: đường đi; (on track) đúng tiến độ
trade-off: sự đánh đổi
traffic: giao thông
train: tàu hỏa
training: đào tạo
treat: đối xử, điều trị
tree: cái cây
trek: chuyến đi bộ đường dài
tried: đã thử
trip: chuyến đi
trouble: rắc rối, phiền phức
true: đúng, thật
truth: sự thật
try: thử
tuesday: thứ Ba (trong tuần)
turn: lượt; xoay; (turn off) tắt
turned: đã quay, đã xoay
turning: đang xoay; (turning point) bước ngoặt
twelve: mười hai
twenty: hai mươi
twice: hai lần
two: hai
type: loại; gõ phím
udder: bầu vú (của bò)
uncomfortable: không thoải mái
under: dưới
underestimate: đánh giá quá thấp
underestimated: đã đánh giá thấp
understand: hiểu
understanding: sự thông cảm, sự hiểu biết
understands: hiểu
understood: đã hiểu
unexpected: bất ngờ, ngoài dự kiến
unfair: không công bằng
unhappy: không hài lòng
unit: đơn vị, khối
units: các bộ, các khối
unknowns: những điều chưa biết
unless: trừ khi
unlikely: khó xảy ra
unrealistic: không thực tế
until: cho đến khi
up: lên
update: cập nhật, bản cập nhật
updated: đã cập nhật
updates: các bản cập nhật; cập nhật
upper: phía trên
upset: bực mình, buồn
urgent: khẩn cấp, gấp
urgently: một cách gấp gáp
us: chúng tôi, chúng ta (tân ngữ)
use uses: sử dụng
used: đã dùng; (get used to) quen với
useful: hữu ích
using: đang dùng, việc dùng
usually: thường
valid: hợp lệ
value values: giá trị
variable: biến
variety: sự đa dạng
vegetables: rau củ
verify: kiểm chứng
version versions: phiên bản
very: rất
video: video, hình ảnh động
visit: đến thăm; chuyến thăm
visited: đã thăm
visitor: khách tham quan
voltage: điện áp
volts: vôn
wait: chờ
waiting: đang chờ
wake: thức dậy (wake up: đánh thức)
wakes: thức dậy
walk: đi bộ; (walk through) giải thích từng bước
walked: đã đi bộ
want: muốn
wanted: đã muốn
wants: muốn
warning: cảnh báo
warns: cảnh báo
was were: đã là, đã ở
wash: rửa, giặt
waste: lãng phí
watch: xem, theo dõi; đồng hồ đeo tay
watchdog: bộ giám sát (watchdog)
way: cách, con đường
ways: các cách, các hướng
we: chúng tôi, chúng ta
we'd: chúng tôi sẽ, chúng tôi đã
we'll: chúng tôi sẽ
we're: chúng tôi đang, chúng tôi là
we've: chúng tôi đã
weakness: điểm yếu
weaknesses weakness: điểm yếu
wear: đeo, mặc
weather: thời tiết
wednesday: thứ Tư
week: tuần
weekend: cuối tuần
weeks: các tuần
welcome: chào mừng
well: tốt, giỏi
went: đã đi, đã diễn ra
what: cái gì, gì
what's: cái gì là
whatever: bất cứ điều gì
when: khi nào; khi
whenever: bất cứ khi nào
where: ở đâu
whether: liệu có … không
which: cái nào
while: trong khi; một lúc
who: ai
whole: toàn bộ
why: tại sao
wide: rộng
will: sẽ
willing: sẵn lòng
window: cửa sổ
wires: dây điện
wiring: hệ thống dây nối
wish: ước, mong muốn
witch: phù thủy
with: với, cùng với
within: trong vòng
without: không có, mà không
won't: sẽ không
word: từ
wording: cách diễn đạt
words: từ ngữ
wordy: dài dòng
work: làm việc, hoạt động
works: (nó, anh ấy, cô ấy) làm việc, hoạt động
worked: đã làm việc, đã chạy được
working: làm việc, đang hoạt động
worries: làm lo lắng
worry: lo lắng
worse: tệ hơn
worst: tệ nhất
worth: đáng giá
worthy: xứng đáng
would: sẽ, muốn (lịch sự)
wouldn't: sẽ không
write: viết, ghi
writes: viết, ghi
writing: đang viết
written: được viết, được ghi lại
wrong: sai
wrote: đã viết
year: năm
yearly: hằng năm
years: năm
yes: vâng, có
yesterday: hôm qua
yesterday's: của hôm qua
yet: chưa, vẫn chưa
you: bạn, các bạn
you'd: bạn sẽ, bạn đã
you'll: bạn sẽ
you're: bạn là, bạn đang
you've: bạn đã
your: của bạn
yours: của bạn
yourself: chính bạn
zeal: lòng nhiệt huyết
zero: số không
zip: nén tệp; khóa kéo
zoo: sở thú
`;
export const parseWords = text => new Map(text.trim().split('\n').flatMap(line => { const i = line.indexOf(': '); return line.slice(0, i).split(' ').map(w => [w, line.slice(i + 2)]); }));

// English text to Vietnamese, for every text of a course.
export function textsFor(lessons, sounds, viLessons, setups, phrases) {
  const texts = new Map(), add = (en, vi) => texts.set(en, vi);
  lessons.forEach((l, i) => {
    const v = viLessons[i];
    l.repeat.forEach((s, n) => add(s, v.repeat[n])); l.role.turns.forEach((t, n) => { add(t.them, v.turns[n].them); add(t.you, v.turns[n].you); }); add(l.role.setup, setups[i]);
    if (l.talk) { add(l.talk.question, v.question); l.talk.hints.forEach((s, n) => add(s, v.hints[n])); add(l.talk.sample, v.sample); }
    if (l.grammar) for (const d of [l.grammar.model, ...l.grammar.drills]) add(d.text, d.vi);
  });
  for (const [id, s] of Object.entries(sounds)) s.phrases.forEach((x, n) => add(x, phrases[id][n]));
  return texts;
}
const pack = ({ lessons, sounds }, viLessons, setups, phrases, words) => {
  const texts = textsFor(lessons, sounds, viLessons, setups, phrases);
  return { lessons: viLessons, setups, phrases, words, meaning: text => texts.get(text) ?? words.get(cleanWord(text)) };
};
const WORK_WORDS = parseWords(WORDS);
export const VI = {
  work: pack(PACKS.work, parseBlocks(BLOCKS), SETUPS, WORK_PHRASES, WORK_WORDS),
  dental: pack(PACKS.dental, parseBlocks(DENTAL.BLOCKS), DENTAL.SETUPS, DENTAL.PHRASES, new Map([...WORK_WORDS, ...parseWords(DENTAL.WORDS)])),
};

// The Vietnamese for a text or a word of the lessons of this page's course.
export const { lessons: VI_LESSONS, phrases: VI_PHRASES, words: VI_WORDS, meaning } = VI[COURSE];
